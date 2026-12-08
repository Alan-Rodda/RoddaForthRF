#!/usr/bin/env python3
"""Convert Rodda Forth EXPORT-V2 text to AVRASM2 Flash colon definitions.
Python 3.9+, standard library only. No firmware flashing is performed.
"""
from __future__ import annotations
import argparse, ast, hashlib, os, re, sys, tempfile
from dataclasses import dataclass, field
from pathlib import Path

class ConversionError(ValueError): pass
@dataclass
class Word:
    name: str
    rows: list = field(default_factory=list)
    kind: str = 'colon'
    value: int = 0

BRANCHES={'BRANCH','0BRANCH','(LOOP)','(+LOOP)','(?DO)'}
STRINGS={'S"','."'}
LABEL=re.compile(r'^([A-Za-z_][A-Za-z_0-9]*):')

def number(text,low,high):
    if not re.fullmatch(r'-?\d+',text): raise ConversionError(f'Expected decimal integer, got {text!r}')
    v=int(text)
    if not low<=v<=high: raise ConversionError(f'Value {v} is outside {low}..{high}')
    return v

def read_export(text):
    lines=text.splitlines()
    starts=[i for i,s in enumerate(lines) if s.strip()=='EXPORT-V2']
    if len(starts)!=1: raise ConversionError('Capture must contain exactly one complete EXPORT-V2 export.')
    start=starts[0];ends=[i for i,s in enumerate(lines) if s.strip()=='END-EXPORT']
    if len(ends)!=1 or ends[0]<=start: raise ConversionError('Missing or repeated END-EXPORT; capture one complete export.')
    words=[];seen=set();word=None;expected=0
    for lineno,raw in enumerate(lines[start+1:ends[0]],start+2):
        line=raw.strip()
        if not line:continue
        try:
            if line=='ERROR-EXPORT':raise ConversionError('Device reported ERROR-EXPORT.')
            if line.startswith('MakeDef '):
                m=re.fullmatch(r'MakeDef "([^"\r\n]+)"',line)
                if not m:raise ConversionError('Malformed MakeDef header.')
                name=m[1]
                if not 1<=len(name)<=15 or any(ord(c)<33 or ord(c)>126 or c in ';\\' for c in name):
                    raise ConversionError('Word names must be 1..15 printable ASCII characters, without quotes, semicolons or backslashes.')
                name=name.upper()
                if name in seen:raise ConversionError(f'Duplicate name {name}; retain one definition or rename before exporting.')
                seen.add(name);word=Word(name);words.append(word);expected=0;continue
            if word is None:raise ConversionError('Expected MakeDef before body records.')
            if line.startswith('CREATED ') or line.startswith('BYTE '):
                raise ConversionError(f'{word.name}: mutable CREATE/VARIABLE storage needs SRAM allocation and initialisation; it cannot be converted to a Flash colon thread.')
            if line.startswith('CONSTANT '):
                if word.rows or word.kind!='colon':raise ConversionError('CONSTANT must be the only body record.')
                word.kind='constant';word.value=number(line[9:],0,65535);continue
            if word.kind!='colon':raise ConversionError('Unexpected record after CONSTANT.')
            a=line.split()
            if len(a)<2:raise ConversionError('Expected offset and word name.')
            offset=number(a[0],0,65535);name=a[1].upper();args=a[2:]
            if offset!=expected:raise ConversionError(f'{word.name}: expected byte offset {expected}, got {offset}.')
            if name=='LIT':
                if len(args)!=1:raise ConversionError('LIT requires one cell.')
                values=[number(args[0],0,65535)];size=4
            elif name in BRANCHES:
                if len(args)!=1:raise ConversionError('Branch requires one displacement.')
                values=[number(args[0],-32768,32767)];size=4
            elif name in STRINGS:
                if not args:raise ConversionError('String requires a byte count.')
                count=number(args[0],0,120)
                if len(args)!=count+1:raise ConversionError('String byte count does not match its data.')
                values=[count]+[number(v,0,255) for v in args[1:]];size=4+(count+1)//2*2
                if name=='S"':raise ConversionError('S" currently returns an SRAM address; this firmware has no Flash-address string support. Keep this definition in RAM.')
            else:
                if args:raise ConversionError(f'{name}: unexpected inline operand.')
                if re.fullmatch(r'-?\d+',name):raise ConversionError('Unresolved numeric XT; re-export after giving the referenced word a resolvable name.')
                values=[];size=2
            word.rows.append((offset,name,values));expected+=size
        except ConversionError as e:raise ConversionError(f'Line {lineno}: {e}') from e
    for w in words:
        if w.kind=='constant':continue
        if not w.rows or w.rows[-1][1]!='EXIT':raise ConversionError(f'{w.name}: colon body must end with EXIT.')
        offsets={r[0] for r in w.rows}
        for off,name,args in w.rows:
            if name in BRANCHES and off+2+args[0] not in offsets:
                raise ConversionError(f'{w.name}: branch at {off} targets {off+2+args[0]}, not an instruction boundary.')
    return words

def expression(text,symbols):
    def visit(n):
        if isinstance(n,ast.Constant) and isinstance(n.value,int):return n.value
        if isinstance(n,ast.Name) and n.id in symbols:return symbols[n.id]
        if isinstance(n,ast.BinOp) and isinstance(n.op,(ast.Add,ast.Sub)):
            a,b=visit(n.left),visit(n.right);return a+b if isinstance(n.op,ast.Add) else a-b
        if isinstance(n,ast.Compare) and len(n.ops)==1 and isinstance(n.ops[0],(ast.Eq,ast.NotEq)):
            a,b=visit(n.left),visit(n.comparators[0]);return int(a==b if isinstance(n.ops[0],ast.Eq) else a!=b)
        raise ConversionError(f'Unsupported source conditional/expression: {text}')
    try:return visit(ast.parse(text,mode='eval').body)
    except (SyntaxError,KeyError) as e:raise ConversionError(f'Cannot read source expression {text}') from e

def source_symbols(folder,output):
    symbols={};names={};labels=set();stack=[];pending=None
    def walk(path):
        nonlocal pending
        path=path.resolve()
        if path in {output.resolve(),(folder/'08_generated_dictionary.inc').resolve()}:return
        if path in stack:raise ConversionError(f'Include cycle at {path.name}')
        if not path.is_file():raise ConversionError(f'Missing source include: {path}')
        stack.append(path);conditions=[];active=True;macro=False
        for raw in path.read_text(encoding='utf-8-sig').splitlines():
            line=raw.split(';',1)[0].strip()
            if line.lower().startswith('.macro '):macro=True;continue
            if line.lower()=='.endmacro':macro=False;continue
            if macro:continue
            if line.startswith('.if '):
                truth=bool(expression(line[4:],symbols)) if active else False
                conditions.append((active,truth));active=active and truth;continue
            if line=='.else':
                parent,truth=conditions[-1];active=parent and not truth;continue
            if line=='.endif':
                active=conditions.pop()[0];continue
            if not active:continue
            m=re.fullmatch(r'\.equ\s+(\w+)\s*=\s*(.+)',line)
            if m:
                try:symbols[m[1]]=expression(m[2],symbols)
                except ConversionError:pass # unused high()/register equates are not needed
                continue
            m=re.fullmatch(r'\.include\s+"([^"]+)"',line)
            if m:
                if m[1].lower()=='m4809def.inc':continue # device-pack symbols are irrelevant to word lookup
                walk(path.parent/m[1]);continue
            m=re.fullmatch(r'(MakeDef|RuntimeName)\s+"([^"]+)"',line)
            if m:pending=m[2].upper();continue
            m=LABEL.match(line)
            if m:
                labels.add(m[1])
                if pending is not None:names[pending]=m[1];pending=None
        if conditions:raise ConversionError(f'Unbalanced conditionals in {path.name}')
        stack.pop()
    walk(folder/'main.asm')
    for name,label in [('."','XT_DOT_QUOTE'),('S"','XT_S_QUOTE')]:
        if label in labels:names[name]=label
    return names,labels

def generated_label(name):
    slug=re.sub(r'[^A-Z0-9_]','_',name)[:20]
    return 'XT_GEN_'+slug+'_'+hashlib.sha256(name.encode('ascii')).hexdigest()[:10].upper()

def convert(text,folder,output):
    words=read_export(text);base,labels=source_symbols(folder,output)
    generated={w.name:generated_label(w.name) for w in words}
    for w in words:
        if w.name in base:raise ConversionError(f'{w.name} already exists in the Flash dictionary. Rename it before exporting to avoid shadowing.')
        if generated[w.name] in labels:raise ConversionError(f'Assembler label collision for {w.name}.')
    lookup={**base,**generated}
    for required in ('LIT','EXIT'):
        if required not in lookup:raise ConversionError(f'Source dictionary is missing {required}.')
    out=['; Generated from EXPORT-V2 by convert_export.py. Do not edit by hand.',
         '; Include before FLASH_LAST_HEADER in 06_flash_colon_definitions.inc.',
         '; Flash XTs are word addresses; branch destinations below are BYTE addresses.','']
    for w in words:
        prefix=generated[w.name];out += [f'MakeDef "{w.name}"',prefix+':','    jmp DOCOL']
        if w.kind=='constant':
            out += [f'    .dw {lookup["LIT"]}',f'    .dw {w.value}',f'    .dw {lookup["EXIT"]}',''];continue
        targets={off+2+args[0] for off,name,args in w.rows if name in BRANCHES}
        for off,name,args in w.rows:
            if off in targets:out.append(f'{prefix}_B{off}:')
            if name not in lookup:raise ConversionError(f'{w.name}: unknown dependency {name}; include it in the export or add it to Flash first.')
            out.append(f'    .dw {lookup[name]}')
            if name=='LIT':out.append(f'    .dw {args[0]}')
            elif name in BRANCHES:out.append(f'    .dw {prefix}_B{off+2+args[0]}*2')
            elif name in STRINGS:
                count,*data=args;out.append(f'    .dw {count}')
                if count:
                    data=data+([0] if count%2 else [])
                    out.append('    .db '+', '.join(str(v) for v in data))
        out.append('')
    return '\n'.join(out),len(words)

def main(argv=None):
    here=Path(__file__).resolve().parent
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('capture',type=Path,help='Saved terminal capture containing one EXPORT-V2 block')
    ap.add_argument('--source-dir',type=Path,default=here,help='Firmware folder containing main.asm (default: script folder)')
    ap.add_argument('-o','--output',type=Path,default=here/'08_generated_dictionary.inc')
    a=ap.parse_args(argv)
    try:
        output=a.output.resolve();folder=a.source_dir.resolve()
        if output==a.capture.resolve():raise ConversionError('Input and output must be different files.')
        if output.suffix.lower()!='.inc':raise ConversionError('Output must have the .inc extension.')
        if output.name in {p.name for p in folder.glob('0[0-7]_*.inc')} or output.name=='main.asm':
            raise ConversionError('Refusing to overwrite a core firmware file.')
        result,count=convert(a.capture.read_text(encoding='utf-8-sig'),folder,output)
        output.parent.mkdir(parents=True,exist_ok=True)
        fd,tmp=tempfile.mkstemp(prefix=output.name+'.',suffix='.tmp',dir=output.parent)
        try:
            with os.fdopen(fd,'w',encoding='ascii',newline='\n') as f:f.write(result)
            os.replace(tmp,output)
        finally:
            if Path(tmp).exists():Path(tmp).unlink()
        print(f'Converted {count} definition(s): {output}')
        print('Rebuild main.asm in Microchip Studio and flash the resulting HEX.')
        return 0
    except (ConversionError,OSError,UnicodeError) as e:
        print(f'Conversion failed: {e}',file=sys.stderr);return 1
if __name__=='__main__':sys.exit(main())
