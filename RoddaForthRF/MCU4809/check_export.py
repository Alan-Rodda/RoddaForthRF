"""Execute generated EXPORT instructions with host stubs for existing I/O/lookup.
This checks AVR register/pointer logic; it is not an AVR assembler or radio test.
"""
from pathlib import Path
import re, struct
p=Path(__file__).resolve().with_name('07_export.inc')
code=[]; labels={}
for line in p.read_text().splitlines():
    line=line.split(';')[0].strip()
    if not line or line.startswith('.') or line.startswith('MakeDef'): continue
    if line.endswith(':'): labels[line[:-1]]=len(code)
    else: code.append(line)
regs={'XL':26,'XH':27,'ZL':30,'ZH':31,'char':23}
sym={'ram_latest':0x100,'ram_thread_here':0x102,'export_base':0x104,'compile_mode':0x106,'token_len':0x107,'token':0x120,'export_cursor':0x108,
     'LIT_RUNTIME':0x1111,'XT_DOT_QUOTE':0x1122,'XT_S_QUOTE':0x1133,'XT_BRANCH':0x1144,'XT_0BRANCH':0x1155,
     'XT_LOOP_RUNTIME':0x1166,'XT_PLUS_LOOP_RUNTIME':0x1177,'XT_QDO_RUNTIME':0x1188}
for i,k in enumerate(['EXPORT_BEGIN_TEXT','EXPORT_ERROR_TEXT','EXPORT_STREAM_BEGIN_TEXT','EXPORT_STREAM_END_TEXT','EXPORT_CONSTANT_TEXT','EXPORT_CREATED_TEXT','EXPORT_BYTE_TEXT']): sym[k]=0x200+i*0x20
names={sym[k]:v for k,v in [('LIT_RUNTIME','LIT'),('XT_DOT_QUOTE','."'),('XT_S_QUOTE','S"'),('XT_BRANCH','BRANCH'),('XT_0BRANCH','0BRANCH'),('XT_LOOP_RUNTIME','(LOOP)'),('XT_PLUS_LOOP_RUNTIME','(+LOOP)'),('XT_QDO_RUNTIME','(?DO)')]}
names.update({0x2222:'DUP',0x2233:'+',0x2244:'EXIT',0x2255:'(DO)'})
def cells(*v): return b''.join(struct.pack('<H',x&65535) for x in v)
def run(payload,name='TEST',base=0x3000, marker=0xffff,missing=False,older=False,bare=False,empty=False,extra_defs=()):
    r=[0]*32; m=bytearray(65536); stack=[]; calls=[]; out=[]; z=c=False
    def reg(s): return regs[s] if s in regs else int(s[1:])
    def val(s):
        s=s.strip()
        if s.startswith('low('): return val(s[4:-1])&255
        if s.startswith('high('): return (val(s[5:-1])>>8)&255
        if s.startswith("'"): return ord(s[1:-1])
        if s.startswith('-'): return -val(s[1:])
        if '+' in s: return sum(val(t) for t in s.split('+'))
        if '*' in s:
            a,b=s.split('*'); return val(a)*val(b)
        return sym[s] if s in sym else int(s,0)
    def pair(i): return r[i]+r[i+1]*256
    def setpair(i,v): r[i]=v&255; r[i+1]=(v>>8)&255
    def write(a,v): m[a:a+2]=cells(v)
    m[sym['token']:sym['token']+len(name)]=name.encode(); m[sym['token_len']]=len(name)
    # The format aligns the marker to an even address.
    head=cells(0)+bytes([len(name)])+name.encode()+(b'\0' if len(name)%2==0 else b'')
    xt=base+len(head)+2; bodybase=xt+2
    m[base:base+len(head)]=head; write(base+len(head),xt); write(xt,marker); m[bodybase:bodybase+len(payload)]=payload
    end=bodybase+len(payload); write(sym['ram_latest'],base); write(sym['ram_thread_here'],end)
    if older:
        m[end:end+3]=cells(base)+b'\x03'; m[end+3:end+6]=b'NEW'; write(end+6,end+8);write(end+8,0xffff);write(end+10,0x2244)
        write(sym['ram_latest'],end);write(sym['ram_thread_here'],end+12)
    localnames=names.copy();localnames[xt]=name
    latest=int.from_bytes(m[sym['ram_latest']:sym['ram_latest']+2],'little')
    top=int.from_bytes(m[sym['ram_thread_here']:sym['ram_thread_here']+2],'little')
    for nm,body,mk in extra_defs:
        h=cells(latest)+bytes([len(nm)])+nm.encode()+(b'\0' if len(nm)%2==0 else b'')
        addr=top+len(h)+2
        m[top:top+len(h)]=h;write(top+len(h),addr);write(addr,mk)
        m[addr+2:addr+2+len(body)]=body
        latest=top;top=addr+2+len(body);localnames[addr]=nm
    write(sym['ram_latest'],0 if empty else latest);write(sym['ram_thread_here'],top)
    setpair(2,0xabc);setpair(4,0xdef);setpair(28,0x2b0a)
    def stub(t):
        nonlocal c
        if t=='TOKEN_NEXT': c=bare
        elif t=='FIND_RAM_WORD':setpair(24,xt);c=missing
        elif t=='SEND_CHAR':out.append(chr(r[23]))
        elif t=='PRINT_U16' or t=='PRINT_SIGNED':
            v=pair(24);out.append(str(v-65536 if t=='PRINT_SIGNED' and v>=32768 else v))
            # Actual PRINT routines clobber r14-r17, r20-r21, X/Z, r24-r25.
            for i in [14,15,16,17,20,21,24,25,26,27,30,31]:r[i]=0xa5
        elif t=='SEE_PRINT_XT':
            v=pair(24);setpair(6,v);out.append(localnames.get(v,str(v)))
            for i in [8,9,14,15,16,17,26,27,30,31]:r[i]=0xa5
        elif t=='PRINT_FLASH':
            ptr=pair(30)//2
            texts={sym['EXPORT_BEGIN_TEXT']:'MakeDef "',sym['EXPORT_ERROR_TEXT']:'ERROR-EXPORT\r\n',sym['EXPORT_STREAM_BEGIN_TEXT']:'EXPORT-V2\r\n',sym['EXPORT_STREAM_END_TEXT']:'END-EXPORT\r\n',sym['EXPORT_CONSTANT_TEXT']:'CONSTANT ',sym['EXPORT_CREATED_TEXT']:'CREATED ',sym['EXPORT_BYTE_TEXT']:'BYTE '}
            # Exercise the radio delay's actual destruction of the XT pair.
            r[24]=r[25]=0
            out.append(texts[ptr])
        else: raise AssertionError(t)
    readonly=bytes(m[base:top])
    pc=labels['EXPORT_NEXT_NAME']
    for step in range(20000):
        line=code[pc];pc+=1; ins,_,args=line.partition(' '); a=[x.strip() for x in args.split(',')]
        if ins in ('jmp','rjmp'):pc=labels[a[0]]
        elif ins=='call':
            if a[0] in labels:calls.append(pc);pc=labels[a[0]]
            else:stub(a[0])
        elif ins=='ret':
            if not calls:break
            pc=calls.pop()
        elif ins in ('breq','brne','brlo','brsh','brcc'):
            take={'breq':z,'brne':not z,'brlo':c,'brsh':not c,'brcc':not c}[ins]
            if take:pc=labels[a[0]]
        elif ins in ('sbrs','sbrc'):
            bit=(r[reg(a[0])]>>val(a[1]))&1
            if bit==(1 if ins=='sbrs' else 0):pc+=1
        elif ins=='push':stack.append(r[reg(a[0])])
        elif ins=='pop':r[reg(a[0])]=stack.pop()
        elif ins=='ldi':r[reg(a[0])]=val(a[1])&255
        elif ins=='lds':r[reg(a[0])]=m[val(a[1])]
        elif ins=='sts':m[val(a[0])]=r[reg(a[1])]
        elif ins=='mov':r[reg(a[0])]=r[reg(a[1])]
        elif ins=='movw':setpair(reg(a[0]),pair(reg(a[1])))
        elif ins=='ld':
            i=26 if a[1].startswith('X') else 30;r[reg(a[0])]=m[pair(i)]
            if a[1].endswith('+'):setpair(i,pair(i)+1)
        elif ins in ('cp','cpc','cpi'):
            x=r[reg(a[0])]; y=val(a[1]) if ins=='cpi' else r[reg(a[1])]; oldz=z
            q=x-y-(int(c) if ins=='cpc' else 0);z=(q&255)==0 and (oldz if ins=='cpc' else True);c=q<0
        elif ins in ('add','adc','sub','sbc','subi','sbci'):
            i=reg(a[0]);y=val(a[1]) if ins.endswith('i') else r[reg(a[1])];y&=255
            carry=int(c) if ins in ('adc','sbc','sbci') else 0
            q=r[i]+y+carry if ins in ('add','adc') else r[i]-y-carry
            r[i]=q&255;z=r[i]==0;c=q<0 or q>255
        elif ins=='adiw':
            i=reg(a[0]);q=pair(i)+val(a[1]);setpair(i,q);z=(q&65535)==0;c=q>65535
        elif ins=='clc':c=False
        elif ins=='sec':c=True
        elif ins=='clr':r[reg(a[0])]=0;z=True
        elif ins=='tst':z=r[reg(a[0])]==0
        elif ins=='or':i=reg(a[0]);r[i]|=r[reg(a[1])];z=r[i]==0
        elif ins in ('inc','dec'):i=reg(a[0]);r[i]=(r[i]+(1 if ins=='inc' else -1))&255;z=r[i]==0
        elif ins in ('lsr','ror','lsl'):
            i=reg(a[0]);q=r[i];oldc=c
            if ins=='lsl':r[i]=(q<<1)&255;c=bool(q&128)
            else:r[i]=(q>>1)+(128 if ins=='ror' and oldc else 0);c=bool(q&1)
            z=r[i]==0
        else:raise AssertionError(line)
    else:raise AssertionError('hung')
    assert bytes(m[base:top])==readonly, "dictionary was modified"
    assert not stack and not calls
    assert pair(2)==0xabc and pair(4)==0xdef and pair(28)==0x2b0a
    return ''.join(out),bodybase

def expect(payload,rows,**kw):
    actual,_=run(payload,**kw)
    expected='EXPORT-V2\r\nMakeDef "TEST"\r\n'+''.join(v+'\r\n' for v in rows)+'END-EXPORT\r\n'
    assert actual==expected,(actual,expected)
expect(cells(0x1111,1,0x1111,2,0x2233,0x2244),['0 LIT 1','4 LIT 2','8 +','10 EXIT'])
expect(cells(0x2222,0x2244),['0 DUP','2 EXIT'],older=True)
_,b=run(b'')
for op,n in [(0x1144,'BRANCH'),(0x1155,'0BRANCH'),(0x1166,'(LOOP)'),(0x1177,'(+LOOP)'),(0x1188,'(?DO)')]:
    expect(cells(op,(b+6)*2,op,b*2,0x2244),[f'0 {n} 4',f'4 {n} -6','8 EXIT'])
expect(cells(0x2255,0x2244),['0 (DO)','2 EXIT'])
for op,n in [(0x1122,'."'),(0x1133,'S"')]:
    for data in [b'',b'A',bytes([32,34,0,13,10]),bytes(range(120))]:
        payload=cells(op,len(data))+data+(b'\0' if len(data)%2 else b'')+cells(0x2244)
        expect(payload,[f'0 {n} {len(data)}'+''.join(f' {v}' for v in data),f'{4+(len(data)+1)//2*2} EXIT'])
expect(cells(0x1122,3)+b'ABC\0'+cells(0x2244),['0 ." 3 65 66 67','8 EXIT'],base=0x30ee)
for payload in [b'\0',cells(0x1111),cells(0x1144),cells(0x1122),cells(0x1122,121),cells(0x1122,5)+b'A']:
    t,_=run(payload);assert 'ERROR-EXPORT' in t and 'END-EXPORT' not in t
for kw in [{'missing':True},{'marker':0xfffc}]:
    t,_=run(cells(0x2244),**kw);assert 'ERROR-EXPORT' in t and 'END-EXPORT' not in t
expect(cells(42),['CONSTANT 42'],marker=0xfffd)
for data in [b'',b'A',bytes([0,255,34,10])]:
    expect(data,['CREATED '+str(len(data))]+['BYTE '+str(v) for v in data],marker=0xfffe)
t,_=run(b'\0',marker=0xfffd);assert 'ERROR-EXPORT' in t and 'END-EXPORT' not in t
t,_=run(cells(0x2244),bare=True,empty=True);assert t=='EXPORT-V2\r\nEND-EXPORT\r\n',t
expect(cells(0x1111,7,0x2244),['0 LIT 7','4 EXIT'],bare=True)
_,b=run(b'');oldxt=b-2
t,_=run(cells(0x2244),bare=True,extra_defs=[('SECOND',cells(oldxt,0x2244),0xffff),('VAR',cells(0),0xfffe),('CONST',cells(42),0xfffd),('LAST',cells(0x2244),0xffff)])
assert t.count('EXPORT-V2\r\n')==1 and t.count('END-EXPORT\r\n')==1,t
assert t.count('MakeDef ')==5 and t.count('\r\n\r\nMakeDef ')==4,t
assert t.index('MakeDef "TEST"')<t.index('MakeDef "SECOND"')<t.index('MakeDef "VAR"')<t.index('MakeDef "CONST"')<t.index('MakeDef "LAST"'),t
assert '0 TEST\r\n2 EXIT' in t and 'CREATED 2\r\nBYTE 0\r\nBYTE 0' in t and 'CONSTANT 42' in t,t
assert t.startswith('EXPORT-V2\r\nMakeDef ') and t.endswith('0 EXIT\r\nEND-EXPORT\r\n'),t
assert 'EXPORT-V1' not in t and 'EXPORT-ALL' not in t,t
t,_=run(cells(0x1111,1,0x2244),bare=True,extra_defs=[('TEST',cells(0x1111,2,0x2244),0xffff)])
assert t.count('MakeDef "TEST"')==2 and t.index('LIT 1')<t.index('LIT 2'),t
t,_=run(cells(0x1111),bare=True,extra_defs=[('LATER',cells(0x2244),0xffff)])
assert 'ERROR-EXPORT' in t and 'END-EXPORT' not in t and 'LATER' not in t,t
t,_=run(cells(0x2244),extra_defs=[('SECOND',cells(0x2244),0xffff)])
assert t=='EXPORT-V2\r\nMakeDef "TEST"\r\n0 EXIT\r\nEND-EXPORT\r\n',t
print('PASS: simplified stream framing and separators; named/bulk/empty/duplicate-name exports; literals, branches/loops, strings/page carry, constants, binary storage, malformed-record aborts; dictionary/IP/stack pointers preserved.')
