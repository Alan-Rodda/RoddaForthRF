"""Source layout and instruction simulation, not an AVRASM2 or hardware test."""
from pathlib import Path
import ast,re
ROOT=Path(__file__).resolve().parent

def clean(raw):
    quote=None;escape=False
    for i,c in enumerate(raw):
        if c in ('"',"'") and not escape:
            if quote is None:quote=c
            elif quote==c:quote=None
        if c==';' and quote is None:return raw[:i].strip()
        escape=(c=='\\' and not escape)
        if c!='\\':escape=False
    return raw.strip()

def expression(s,sy):
    def calc(n):
        if isinstance(n,ast.Constant):return n.value if isinstance(n.value,int) else ord(n.value)
        if isinstance(n,ast.Name):return sy[n.id]
        if isinstance(n,ast.UnaryOp) and isinstance(n.op,ast.USub):return -calc(n.operand)
        if isinstance(n,ast.BinOp):
            a,b=calc(n.left),calc(n.right)
            return {ast.Add:lambda:a+b,ast.Sub:lambda:a-b,ast.Mult:lambda:a*b,ast.BitAnd:lambda:a&b}[type(n.op)]()
        if isinstance(n,ast.Compare):
            a,b=calc(n.left),calc(n.comparators[0]);return int(a==b if isinstance(n.ops[0],ast.Eq) else a!=b)
        if isinstance(n,ast.Call):
            v=calc(n.args[0]);return v&255 if n.func.id=='low' else (v>>8)&255
        raise ValueError(ast.dump(n))
    return calc(ast.parse(s,mode='eval').body)

class Project:
    def __init__(self):
        self.sy={};self.labels={};self.code={};self.flash={};self.pc=0;self.ram=0;self.segment='flash';self.top=0;self.ramtop=0
        self.read(ROOT/'main.asm')
        for addr,expr in getattr(self,'pending_words',[]):
            value=expression(expr,self.sy)&65535;self.flash[addr]=value&255;self.flash[addr+1]=value>>8
        for pc,(op,args,size,_,_) in self.code.items():
            if op=='jmp':
                value=expression(args,self.sy);self.flash[pc*2]=12;self.flash[pc*2+1]=148
                self.flash[pc*2+2]=value&255;self.flash[pc*2+3]=value>>8
    def read(self,path):
        active=True;condition=[];macro=False
        for line_no,raw in enumerate(re.sub(r'/\*.*?\*/','',path.read_text(),flags=re.S).splitlines(),1):
            line=clean(raw)
            if not line:continue
            if line.lower().startswith('.macro '):macro=True;continue
            if line.lower()=='.endmacro':macro=False;continue
            if macro:continue
            if line.startswith('.if '):
                v=bool(expression(line[4:],self.sy)) if active else False;condition.append((active,v));active=active and v;continue
            if line=='.else':a,v=condition[-1];active=a and not v;continue
            if line=='.endif':active=condition.pop()[0];continue
            if not active:continue
            if line.startswith('.include '):
                name=line.split('"')[1]
                if name!='m4809def.inc':self.read(path.parent/name)
                continue
            if line.startswith('.error '):raise AssertionError(line)
            if line.startswith(('.equ ','.set ')):
                k,v=line[5:].split('=',1);self.sy[k.strip()]=expression(v.strip(),self.sy);continue
            if line=='.cseg':self.segment='flash';continue
            if line=='.dseg':self.segment='ram';continue
            if line.startswith('.org '):
                v=expression(line[5:],self.sy)
                if self.segment=='ram':self.ram=v
                else:self.pc=v
                continue
            if ': .byte ' in line:
                k,n=line.split(': .byte ');self.sy[k.strip()]=self.ram;self.ram+=int(n);self.ramtop=max(self.ramtop,self.ram);continue
            label=re.match(r'^(\w+):\s*(.*)$',line)
            if label:
                k=label[1];assert k not in self.labels,('duplicate',k);self.sy[k]=self.pc;self.labels[k]=self.pc;line=label[2]
                if not line:continue
            if line.startswith('FlashToken '):
                self.code[self.pc]=('jmp','FLASH_FETCH_TOKEN',2,path.name,line_no)
                if not hasattr(self,'pending_words'):self.pending_words=[]
                self.pending_words.append((self.pc*2+4,line.split()[1]));self.pc+=3;self.top=max(self.top,self.pc);continue
            if line.startswith('MakeDef ') or line.startswith('RuntimeName '):
                name=line.split('"')[1]
                if line.startswith('MakeDef '):
                    old=getattr(self,'link',0);data=[old&255,old>>8,len(name)]+list(name.encode());self.link=self.pc
                    if len(data)%2:data.append(0)
                else:
                    data=([0] if len(name)%2==0 else [])+[0xa5,0x5a]+list(name.encode())+[len(name)]
                for i,v in enumerate(data):self.flash[self.pc*2+i]=v
                self.pc+=len(data)//2;continue
            if line.startswith('.db '):
                data=[]
                for node in ast.parse('['+line[4:]+']',mode='eval').body.elts:
                    if isinstance(node,ast.Constant) and isinstance(node.value,str):data.extend(node.value.encode('ascii'))
                    else:data.append(expression(ast.unparse(node),self.sy)&255)
                if len(data)%2:data.append(0)
                for i,v in enumerate(data):self.flash[self.pc*2+i]=v
                self.pc+=len(data)//2;self.top=max(self.top,self.pc);continue
            if line.startswith('.dw '):
                if not hasattr(self,'pending_words'):self.pending_words=[]
                for v in line[4:].split(','):self.pending_words.append((self.pc*2,v.strip()));self.pc+=1
                self.top=max(self.top,self.pc);continue
            if line.startswith('.'):continue
            op,_,args=line.partition(' ');args=args.strip();size=2 if op.lower() in ('lds','sts','call','jmp') else 1
            if self.pc in self.code:raise AssertionError(('overlap',path.name,line_no,self.pc))
            self.code[self.pc]=(op.lower(),args,size,path.name,line_no)
            self.pc+=size;self.top=max(self.top,self.pc)

R={'YL':28,'YH':29,'XL':26,'XH':27,'ZL':30,'ZH':31,'char':23,'ticks':22,'temp':16,'count':17,'flags':18,'regnum':20,'value':21,'FRP_L':4,'FRP_H':5}
def reg(s):return R[s] if s in R else int(s[1:])

class VM:
    def __init__(self,project,byte_stubs=True,ack=0x3c,fault_at=None):
        self.p=project;self.sy=project.sy.copy();self.r=[0]*32;self.mem=bytearray(65536);self.stack=[];self.calls=[];self.c=self.z=False;self.s=False
        self.tx=[];self.active=None;self.ack=ack;self.byte_stubs=byte_stubs;self.fault_at=fault_at;self.writes=0;self.scl_stuck=False;self.sda_stuck=False;self.ack_low=True
        self.bit_events=[];self.io={};self.forth=[];self.under=0;self.over=0;self.nowsteps=0
        for i,name in enumerate(['PORTA_IN','PORTA_OUTCLR','PORTA_DIRCLR','PORTA_DIRSET','PORTA_PIN2CTRL','PORTA_PIN3CTRL','PORTF_PIN2CTRL','PORTF_PIN3CTRL','PORTF_DIRCLR']):self.sy[name]=0x400+i
        self.direction=0;self.out_latch=0
        for i,v in [(2,0xabc),(4,0xdef),(28,0x2b20)]:self.setpair(i,v)
    def pair(self,i):return self.r[i]|(self.r[i+1]<<8)
    def setpair(self,i,v):self.r[i]=v&255;self.r[i+1]=(v>>8)&255
    def e(self,s):return expression(s.strip(),self.sy)
    def load(self,s):
        a=self.e(s)
        if s=='PORTA_IN':
            if self.scl_stuck:return 0
            return 0x08 | (0 if self.sda_stuck or (self.ack_low and self.in_ack) else 0x04)
        return self.mem[a]
    def write(self,s,v):
        a=self.e(s);self.mem[a]=v;self.io[s]=v
        if s=='PORTA_DIRSET':self.direction|=v
        if s=='PORTA_DIRCLR':
            self.direction&=~v
            if v&8:self.bit_events.append(0 if self.direction&4 else 1)
        if s=='PORTA_OUTCLR':self.out_latch&=~v
    def stub(self,target):
        self.in_ack=target=='OLED_I2C_WRITE' # unused for byte stubs
        if target=='DELAY_MS':self.r[24]=self.r[25]=self.r[22]=0;return True
        if target=='POP_CELL':
            self.c=not bool(self.forth)
            if not self.c:self.setpair(24,self.forth.pop())
            return True
        if target=='PUSH_CELL':self.forth.append(self.pair(24));self.c=False;return True
        if target=='WORD_UNDERFLOW':self.under+=1;return True
        if target=='WORD_OVERFLOW':self.over+=1;return True
        if not self.byte_stubs:return False
        if target=='OLED_I2C_START':self.active=[];self.c=False;return True
        if target=='OLED_I2C_STOP':
            if self.active is not None:self.tx.append(self.active);self.active=None
            self.c=False;return True
        if target=='OLED_I2C_WRITE':
            v=self.r[24];self.writes+=1
            first=not self.active;self.active.append(v)
            fail=(first and v!=self.ack*2) or self.writes==self.fault_at
            self.r[16]=0x55;self.r[17]=0;self.r[18]=0xAA;self.r[19]=0xBB;self.r[20]=0xCC
            self.c=fail
            if fail:self.mem[self.sy['oled_error']]=1
            return True
        return False
    def run(self,target,value=None):
        if value is not None:self.setpair(24,value)
        pc=self.p.labels[target];self.calls=[];self.in_ack=False;self.bit_events=[]
        steps=0
        while steps<1000000:
            steps+=1;op,args,size,_,_=self.p.code[pc];nextpc=pc+size
            a=[x.strip() for x in args.split(',')] if args else []
            if target=='OLED_I2C_WRITE' and not self.byte_stubs:
                # Ninth rising edge is the ACK bit; low-level helpers otherwise run unmodified.
                self.in_ack=len(self.bit_events)>=8
            if op in ('jmp','rjmp'):
                if a[0]=='NEXT' and not getattr(self,'threaded',False):break
                nextpc=self.p.labels[a[0]]
            elif op in ('call','rcall'):
                if not self.stub(a[0]):self.calls.append(nextpc);nextpc=self.p.labels[a[0]]
            elif op=='ijmp':nextpc=self.pair(30)
            elif op=='ret':
                if not self.calls:break
                nextpc=self.calls.pop()
            elif op.startswith('br'):
                take={'brcc':not self.c,'brcs':self.c,'brlo':self.c,'brsh':not self.c,'breq':self.z,'brne':not self.z,'brlt':self.s,'brge':not self.s}[op]
                if take:nextpc=self.p.labels[a[0]]
            elif op in ('sbrc','sbrs'):
                bit=(self.r[reg(a[0])]>>self.e(a[1]))&1
                if bit==(0 if op=='sbrc' else 1):nextpc+=self.p.code[nextpc][2]
            elif op=='ldi':self.r[reg(a[0])]=self.e(a[1])&255
            elif op=='lds':self.r[reg(a[0])]=self.load(a[1])
            elif op=='sts':self.write(a[0],self.r[reg(a[1])])
            elif op=='mov':self.r[reg(a[0])]=self.r[reg(a[1])]
            elif op=='movw':self.setpair(reg(a[0]),self.pair(reg(a[1])))
            elif op=='push':self.stack.append(self.r[reg(a[0])])
            elif op=='pop':self.r[reg(a[0])]=self.stack.pop()
            elif op in ('ld','st'):
                pointer=a[1] if op=='ld' else a[0]
                ix={'X':26,'Y':28,'Z':30}[pointer.lstrip('-')[0]];addr=self.pair(ix)
                if pointer.startswith('-'):
                    addr=(addr-1)&65535;self.setpair(ix,addr)
                if op=='ld':self.r[reg(a[0])]=self.mem[addr]
                else:self.mem[addr]=self.r[reg(a[1])]
                if pointer.endswith('+'):self.setpair(ix,addr+1)
            elif op=='lpm':
                self.r[reg(a[0])]=self.p.flash[self.pair(30)]
                if a[1]=='Z+':self.setpair(30,self.pair(30)+1)
            elif op in ('clc','sec'):self.c=op=='sec'
            elif op in ('clr','ser'):self.r[reg(a[0])]=255 if op=='ser' else 0;self.z=op=='clr' if op=='clr' else self.z
            elif op=='tst':self.z=self.r[reg(a[0])]==0
            elif op in ('inc','dec'):
                i=reg(a[0]);self.r[i]=(self.r[i]+(1 if op=='inc' else -1))&255;self.z=self.r[i]==0
            elif op=='adiw':
                i=reg(a[0]);n=self.pair(i)+self.e(a[1]);self.setpair(i,n);self.c=n>65535;self.z=(n&65535)==0
            elif op=='sbiw':
                i=reg(a[0]);n=self.pair(i)-self.e(a[1]);self.setpair(i,n);self.c=n<0;self.z=(n&65535)==0
            elif op in ('andi','ori','eor','or'):
                i=reg(a[0]);v=self.r[reg(a[1])] if op in ('eor','or') else self.e(a[1]);self.r[i]=(self.r[i]&v) if op=='andi' else (self.r[i]|v) if op in ('ori','or') else (self.r[i]^v);self.z=self.r[i]==0
            elif op=='swap':i=reg(a[0]);self.r[i]=((self.r[i]<<4)|(self.r[i]>>4))&255
            elif op in ('lsr','ror'):
                i=reg(a[0]);v=self.r[i];self.r[i]=(v>>1)|((int(self.c)<<7) if op=='ror' else 0);self.c=bool(v&1);self.z=self.r[i]==0
            elif op in ('cp','cpc','sub','sbc'):
                i=reg(a[0]);v=self.r[reg(a[1])];oldz=self.z;n=self.r[i]-v-(int(self.c) if op in ('cpc','sbc') else 0)
                self.c=n<0;self.z=(n&255)==0 and (oldz if op in ('cpc','sbc') else True);self.s=bool(n&128)^bool((self.r[i]^v)&(self.r[i]^(n&255))&128)
                if op in ('sub','sbc'):self.r[i]=n&255
            elif op in ('lsl','rol'):
                i=reg(a[0]);v=self.r[i]*2+(int(self.c) if op=='rol' else 0);self.r[i]=v&255;self.c=v>255;self.z=self.r[i]==0
            elif op in ('add','adc','subi','sbci','cpi'):
                i=reg(a[0]);v=self.r[reg(a[1])] if op in ('add','adc') else self.e(a[1])&255;carry=int(self.c) if op in ('adc','sbci') else 0
                n=self.r[i]+v+carry if op in ('add','adc') else self.r[i]-v-carry
                self.c=n<0 or n>255;self.z=(n&255)==0
                if op!='cpi':self.r[i]=n&255
            elif op=='mul':
                self.setpair(0,self.r[reg(a[0])]*self.r[reg(a[1])]);self.z=self.pair(0)==0;self.c=bool(self.r[1]&128)
            elif op=='com':
                i=reg(a[0]);self.r[i]^=255;self.z=self.r[i]==0;self.c=True
            elif op=='nop':pass
            else:raise AssertionError((target,pc,op,args))
            pc=nextpc
        else:raise AssertionError(('execution limit',target,pc))
        assert not self.stack and not self.calls,('stack imbalance',target)
        if not getattr(self,'threaded',False):assert self.pair(2)==0xabc and self.pair(4)==0xdef and self.pair(28)==0x2b20,('engine registers modified',target)
        self.nowsteps+=steps
        return self

if __name__=='__main__':
    p=Project()
    for pc,(op,args,size,file,line) in p.code.items():
        a=[x.strip() for x in args.split(',')] if args else []
        if op.startswith('br'):
            assert a[0] in p.labels,(file,line,args)
            assert -64<=p.labels[a[0]]-pc-1<=63,('branch out of range',file,line,op,args,p.labels[a[0]]-pc-1)
        if op in ('rjmp','rcall'):
            assert a[0] in p.labels,(file,line,args)
            assert -2048<=p.labels[a[0]]-pc-1<=2047,('relative jump out of range',file,line,args)
        if op in ('ldi','subi','sbci','andi','ori','cpi'):assert reg(a[0])>=16,(file,line,args)
        if op=='movw':assert reg(a[0])%2==reg(a[1])%2==0,(file,line,args)
    assert p.top<=0x6000,('Flash exceeds ATmega4809',hex(p.top))
    assert p.sy['servo_us']+2<=0x2b00
    source=(ROOT/'04_threading_dictionary_helpers.inc').read_text()
    assert 'cpi r18, 0x60' not in source
    assert not any('0x60' in (ROOT/f).read_text().split(a)[1].split(b)[0] for f,a,b in [('03_startup_radio_compiler.inc','INLINE_SKIP_CELL:','QDO_RUNTIME:'),('05_flash_primitives.inc','XT_DOT_QUOTE:','DQ_RUNTIME_FLASH:')])
    print('PASS: source symbols, new/changed branch ranges, instruction restrictions; Flash end',hex(p.top),'words; OLED state ends',hex(p.sy['oled_pass']+1))
    # Fake byte-level slave exercises the actual high-level ASM instructions.
    for addr in (0x3c,0x3d):
        v=VM(p,ack=addr).run('OLED_INITIALISE');assert not v.c and v.mem[p.sy['oled_ready']]==1
        assert v.mem[p.sy['oled_address']]==addr and not v.mem[p.sy['oled_error']]
        data=[t for t in v.tx if len(t)>1 and t[1]==0x40];assert len(data)==4 and all(t[2:]==[0]*128 for t in data)
        assert any(t[1:]==[0,0xaf] for t in v.tx)
    for ack in (0x00,):
        v=VM(p,ack=ack).run('OLED_INITIALISE');assert v.c and v.mem[p.sy['oled_error']]==1 and v.mem[p.sy['oled_ready']]==0
    v=VM(p,fault_at=10).run('OLED_INITIALISE');assert v.c and v.mem[p.sy['oled_error']]==1
    v=VM(p).run('OLED_DEMONSTRATE');assert not v.c
    # Character tests compare emitted bytes to glyph/nibble expansion.
    for char in (32,33,63,65,90,95,97,255):
        v=VM(p);v.mem[p.sy['oled_ready']]=1;v.mem[p.sy['oled_address']]=0x3c;v.run('OLED_CHARACTER',char)
        assert not v.c and v.mem[p.sy['oled_x']]==1
        code=char-32 if 97<=char<=122 else char
        if code<32 or code>=96:code=63
        glyph=[p.flash[p.sy['OLED_FONT']*2+(code-32)*5+i] for i in range(5)]
        tx=[t for t in v.tx if len(t)>1 and t[1]==0x40];assert len(tx)==2
        expand=lambda n:sum((3<<(i*2)) for i in range(4) if n&(1<<i))
        assert tx[0][2:]==[expand(b&15) for b in glyph]+[0]
        assert tx[1][2:]==[expand(b>>4) for b in glyph]+[0]
    v=VM(p);v.mem[p.sy['oled_ready']]=1;v.mem[p.sy['oled_address']]=0x3c;v.mem[p.sy['oled_x']]=20;v.run('OLED_CHARACTER',65)
    assert v.mem[p.sy['oled_x']]==0 and v.mem[p.sy['oled_y']]==1
    v=VM(p).run('XT_OLED_DEMO');assert v.forth==[65535]
    v=VM(p,ack=0).run('XT_OLED_INIT');assert v.forth==[0]
    v=VM(p).run('XT_OLED_CLR');assert v.forth==[0] and v.mem[p.sy['oled_error']]==4
    v=VM(p);v.mem[p.sy['oled_ready']]=1;v.forth=[20,1];v.run('XT_OLED_XY');assert v.forth==[65535] and v.mem[p.sy['oled_x']]==20 and v.mem[p.sy['oled_y']]==1
    v=VM(p);v.forth=[21,0];v.run('XT_OLED_XY');assert v.forth==[0] and v.mem[p.sy['oled_error']]==3
    v=VM(p).run('XT_OLED_EMIT');assert v.under==1 and v.forth==[0]
    v=VM(p);v.forth=[20,2];v.run('XT_OLED_XY');assert v.forth==[0] and v.mem[p.sy['oled_error']]==3
    probe=VM(p).run('OLED_INITIALISE');v=VM(p,fault_at=probe.writes).run('OLED_INITIALISE');assert v.c and not v.mem[p.sy['oled_ready']]
    print('PASS: ACK auto-address, init/clear/demo, character glyphs, lowercase/fallback/wrap, public stack effects and failure propagation.')
    # Actual bit-banging routines: verify all data bits, ACK/NACK and bounded stuck-clock paths.
    for byte in (0,1,0x55,0x80,0xa5,0xff):
        v=VM(p,byte_stubs=False).run('OLED_I2C_WRITE',byte)
        assert v.bit_events[:8]==[(byte>>i)&1 for i in range(7,-1,-1)],(byte,v.bit_events)
        assert len(v.bit_events)==9 and not v.c
        assert v.direction&8 and not(v.direction&4)
    v=VM(p,byte_stubs=False);v.ack_low=False;v.run('OLED_I2C_WRITE',0x78);assert v.c and v.mem[p.sy['oled_error']]==1
    v=VM(p,byte_stubs=False);v.scl_stuck=True;v.run('OLED_SCL_HIGH');assert v.c and v.mem[p.sy['oled_error']]==2
    v=VM(p,byte_stubs=False);v.sda_stuck=True;v.run('OLED_I2C_START');assert v.c and v.mem[p.sy['oled_error']]==2
    v=VM(p,byte_stubs=False).run('OLED_I2C_START');assert not v.c and v.direction&12==12
    v.run('OLED_I2C_STOP');assert not v.c and v.direction&12==0
    for public in ('XT_OLED_INIT','XT_OLED_DEMO'):
        v=VM(p,byte_stubs=False);v.scl_stuck=True;v.run(public);assert v.forth==[0] and v.mem[p.sy['oled_error']]==2
    print('PASS: actual I2C write instruction bit order, ACK/NACK, START/STOP, open-drain directions and stuck-clock/data timeouts. No hardware/AVRASM2 validation implied.')

    # New primitive: execute the actual assembly, with byte-level I2C slave stubs.
    def typed(data,address=0x2900,length=None,ready=True,fault=None):
        v=VM(p,fault_at=fault);v.mem[p.sy['oled_ready']]=int(ready);v.mem[p.sy['oled_address']]=0x3c
        v.mem[address:address+len(data)]=data;v.forth=[address,len(data) if length is None else length]
        v.run('XT_OLED_TYPE');return v
    for data in (b'',b'H',b'HELLO',b'HELLO WORLD',b'hello',bytes(range(32,96)),b'A'*120):
        v=typed(data);assert v.forth==[65535] and v.mem[p.sy['oled_error']]==0
        assert v.mem[p.sy['oled_x']]==len(data)%21 and v.mem[p.sy['oled_y']]==(len(data)//21)%2
        actual=[t[2:] for t in v.tx if len(t)>1 and t[1]==0x40]
        # Compare to a sequence of the already tested OLED-EMIT implementation.
        reference=VM(p);reference.mem[p.sy['oled_ready']]=1;reference.mem[p.sy['oled_address']]=0x3c
        for c in data:reference.run('OLED_CHARACTER',c)
        expected=[t[2:] for t in reference.tx if len(t)>1 and t[1]==0x40]
        assert actual==expected
    v=typed(b'HELLO',address=0x29fe);assert v.forth==[65535] # source pointer page carry
    v=typed(b'H',address=0x3fff);assert v.forth==[65535] # end exactly 0x4000
    for addr,length in ((0x27ff,1),(0x4000,1),(0x3fff,2),(0x3000,65535)):
        v=VM(p);v.mem[p.sy['oled_ready']]=1;v.forth=[addr,length];v.run('XT_OLED_TYPE')
        assert v.forth==[0] and v.mem[p.sy['oled_error']]==3 and not v.tx
    v=typed(b'',address=0,length=0);assert v.forth==[65535] and not v.tx
    v=typed(b'HELLO',ready=False);assert v.forth==[0] and v.mem[p.sy['oled_error']]==4
    v=typed(b'HELLO',fault=5);assert v.forth==[0] and v.mem[p.sy['oled_error']]==1
    for args in ([],[5]):
        v=VM(p);v.forth=list(args);v.run('XT_OLED_TYPE');assert v.forth==[0] and v.under==1
    print('PASS: OLED-TYPE: real assembly matches character output; empty/single/multiple/120-byte strings, page carry, SRAM boundaries, invalid ranges, failures and stack underflow.')

    class KeysVM(VM):
        def __init__(self,p,pressed):
            super().__init__(p)
            for i,name in enumerate(['PORTF_PIN4CTRL','PORTF_PIN5CTRL','PORTC_PIN6CTRL','PORTB_PIN2CTRL','PORTB_DIRCLR','PORTC_DIRCLR','PORTF_IN','PORTC_IN','PORTB_IN']):self.sy[name]=0x500+i
            self.inputs={'PORTA_IN':255,'PORTF_IN':255,'PORTC_IN':255,'PORTB_IN':255}
            for mask,port,bit in [(1,'PORTF_IN',4),(2,'PORTF_IN',5),(4,'PORTC_IN',6),(8,'PORTB_IN',2)]:
                if pressed&mask:self.inputs[port]&=~(1<<bit)
        def load(self,s):
            return self.inputs[s] if s in self.inputs else super().load(s)
    for mask in range(16):
        v=KeysVM(p,mask).run('KEYS_READ_RAW');assert v.pair(24)==mask
        assert not v.io and not v.tx # sampling must not drive outputs or touch OLED/radio
        v=KeysVM(p,mask).run('XT_KEYS_FETCH');assert v.forth==[mask]
    v=KeysVM(p,0).run('XT_KEYS_INIT');assert v.forth==[65535]
    assert v.io['PORTF_DIRCLR']==0x30
    assert v.io['PORTC_DIRCLR']==0x40
    assert v.io['PORTB_DIRCLR']==0x04
    for port,bit in [('F',4),('F',5),('C',6),('B',2)]:
        assert v.io['PORT'+port+'_PIN'+str(bit)+'CTRL']==8
    assert set(v.io)=={'PORTF_DIRCLR','PORTC_DIRCLR','PORTB_DIRCLR','PORTF_PIN4CTRL','PORTF_PIN5CTRL','PORTC_PIN6CTRL','PORTB_PIN2CTRL'}
    print('PASS: actual button ASM: all 16 key combinations, public stack results, input directions/pull-ups and no unrelated GPIO writes.')
