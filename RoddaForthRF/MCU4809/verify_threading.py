"""Execute real parser/compiler, dictionary lookup and threading ASM in the VM.
Only radio output/delay and error printing are stubbed; Forth stacks are real SRAM.
This is not an AVRASM2 build or hardware validation.
"""
from verify_oled import Project, VM

p=Project()

class ThreadVM(VM):
    def __init__(self):
        super().__init__(p)
        self.threaded=True
        self.setpair(2,0)
        self.setpair(4,p.sy['return_stack'])
        self.setpair(28,p.sy['data_stack'])
        self.output=[]
        self.run('INIT_RAM_DICTIONARY')
    def stub(self,target):
        if target in ('POP_CELL','PUSH_CELL'):return False
        if target=='PRINT_FLASH':
            ptr=self.pair(30)
            while self.p.flash.get(ptr,0):self.output.append(self.p.flash[ptr]);ptr+=1
            return True
        if target=='SEND_CHAR':self.output.append(self.r[23]);return True
        if target=='WORD_UNDERFLOW':self.under+=1;return True
        if target=='WORD_OVERFLOW':self.over+=1;return True
        if target=='DELAY_MS':return True
        return False
    def values(self):
        count=self.mem[p.sy['stack_depth']];base=p.sy['data_stack']
        return [self.mem[base+2*i]|self.mem[base+2*i+1]<<8 for i in range(count)]
    def evaluate(self,line):
        data=line.encode('ascii');assert len(data)<256
        base=p.sy['tib'];self.mem[base:base+len(data)+1]=data+b'\0'
        self.mem[p.sy['tib_len']]=len(data);self.mem[p.sy['parse_pos']]=0
        self.run('INTERPRET_LINE')
        assert self.pair(4)==p.sy['return_stack'],('return stack leak',line,hex(self.pair(4)))
        assert self.pair(28)==p.sy['data_stack']+self.mem[p.sy['stack_depth']]*2,('data stack pointer',line)
        assert not self.under and not self.over,('stack error',line)
        assert self.mem[p.sy['inline_offset']]==0,('offset escaped dispatch',line)
        return self
    def expect(self,line,values):
        self.evaluate(line)
        assert self.values()==[x&65535 for x in values],(line,self.values(),values,bytes(self.output))
        self.evaluate(' '.join('DROP' for _ in values))
        self.output.clear()

v=ThreadVM()
v.expect('21 DOUBLE',[42])
v.expect('FGLIT',[123])
v.expect('0 FGBR',[22]);v.expect('1 FGBR',[11])
v.expect('FGLOOP',[3]);v.expect('FGPLUS',[6]);v.expect('FGQDO',[77])
v.evaluate('FGSTR');assert bytes(v.output)==b'Hello';v.output.clear()
v.evaluate(': RL 123 ;')
v.expect('RL',[123])
v.evaluate(': RN RL 7 + ;')
v.expect('RN',[130])
v.evaluate(': MIX 21 DOUBLE 1 + ;')
v.expect('MIX',[43])
v.evaluate(': RETLIT 21 DOUBLE 7 ;')
v.expect('RETLIT',[42,7])
v.evaluate(': RIF IF 11 ELSE 22 THEN ;')
v.expect('0 RIF',[22]);v.expect('1 RIF',[11])
v.evaluate(': RLOOP 0 3 0 DO I + LOOP ;')
v.expect('RLOOP',[3])
v.evaluate(': RPLUS 0 6 0 DO I + 2 +LOOP ;')
v.expect('RPLUS',[6])
v.evaluate(': RQ 77 3 3 ?DO 999 LOOP ;')
v.expect('RQ',[77])
v.evaluate(': RWH 0 BEGIN DUP 4 < WHILE 1 + REPEAT ;')
v.expect('RWH',[4])
v.evaluate(': RUNT 3 BEGIN 1 - DUP 0= UNTIL ;')
v.expect('RUNT',[0])
v.evaluate(': RSTR ." RAM" ;')
v.evaluate('RSTR');assert bytes(v.output)==b'RAM';v.output.clear()
v.evaluate(': REXIT 9 EXIT 999 ;');v.expect('REXIT',[9])
v.evaluate(': RLEAVE 0 5 0 DO I 2 = IF LEAVE THEN 1 + LOOP ;');v.expect('RLEAVE',[2])
v.evaluate('17 CONSTANT C17');v.expect('C17',[17])
v.evaluate('VARIABLE V1');v.evaluate('42 V1 !');v.expect('V1 @',[42])

# Fresh dictionary for multi-level mixed calls without exhausting 512-byte RAM.
v=ThreadVM()
v.evaluate(': BACK 21 DOUBLE ;')
base=p.sy['token'];v.mem[base:base+5]=b'BACK\0';v.mem[p.sy['token_len']]=4
v.run('FIND_WORD');assert not v.c
p.sy['XT_TEST_BACK']=v.pair(24);p.labels['XT_TEST_BACK']=v.pair(24)
# Put a native Flash colon fixture in an otherwise empty Flash hole.
pc=0x4600
p.sy['XT_TEST_MIXED']=pc;p.labels['XT_TEST_MIXED']=pc
for op,arg in [('jmp','DOCOL'),('token','XT_TEST_BACK'),('token','LIT_RUNTIME'),('data','456'),('token','XT_PLUS'),('token','XT_EXIT')]:
    assert pc not in p.code
    if op=='jmp':
        p.code[pc]=('jmp',arg,2,'test-fixture',0)
        value=p.sy[arg];p.flash[pc*2]=12;p.flash[pc*2+1]=148;p.flash[pc*2+2]=value&255;p.flash[pc*2+3]=value>>8;pc+=2
    else:
        value=int(arg) if op=='data' else p.sy[arg]
        p.flash[pc*2]=value&255;p.flash[pc*2+1]=value>>8;pc+=1
v.run('RUN_XT',p.sy['XT_TEST_MIXED']);assert v.values()==[498] and not v.mem[p.sy['inline_offset']]
v.evaluate('DROP')
# A RAM caller invokes the mixed Flash fixture and reads a RAM literal on return.
v.evaluate(': OUTER 0 7 + ;')
base=p.sy['token'];v.mem[base:base+6]=b'OUTER\0';v.mem[p.sy['token_len']]=5;v.run('FIND_WORD')
body=v.pair(24)+2
tokens=[p.sy['XT_TEST_MIXED'],p.sy['LIT_RUNTIME'],7,p.sy['XT_PLUS'],p.sy['XT_EXIT']]
for i,value in enumerate(tokens):v.mem[body+2*i]=value&255;v.mem[body+2*i+1]=value>>8
v.expect('OUTER',[505])

v.evaluate(': TEXT S" ABC" ;')
v.evaluate('TEXT');addr,length=v.values();assert length==3 and v.mem[addr:addr+3]==b'ABC'
v.evaluate('DROP DROP')
for length in (0,1,2,3,4,5):
    name='T'+str(length);text='X'*length
    v.evaluate(': '+name+' ." '+text+'" 99 ;')
    v.evaluate(name);assert bytes(v.output)==text.encode() and v.values()==[99]
    v.evaluate('DROP');v.output.clear()

# SEE decodes the unchanged two-byte token format in both dictionaries.
v.evaluate('SEE FGLIT');assert b'LIT 123' in bytes(v.output),bytes(v.output);v.output.clear()
v.evaluate('SEE BACK');assert b'DOUBLE' in bytes(v.output),bytes(v.output)
print('PASS: actual interpreter/compiler and NEXT/RAM trampoline/LIT/EXIT; Flash fixtures, nested RAM calls, RAM-to-Flash returns, IF/loops/strings/early EXIT/LEAVE/constants/variables.')
print('PASS: Flash -> RAM -> Flash -> return -> Flash literal, RAM -> mixed Flash chain -> RAM literal, empty/odd/even strings, S" and SEE for both formats.')

# Wire export stays byte-for-byte compatible with the existing terminal converter.
v=ThreadVM()
v.evaluate(': ADD2 1 2 + ;')
v.evaluate('EXPORT ADD2')
wire=bytes(v.output).replace(b'\r\n',b'\n')
assert wire==b'EXPORT-V2\nMakeDef "ADD2"\n0 LIT 1\n4 LIT 2\n8 +\n10 EXIT\nEND-EXPORT\n',wire
# Every reserved odd slot contains the RAM fetch-handler XT.
for cell in range(p.sy['RAM_DICT_BASE'],p.sy['RAM_DICT_END'],2):
    addr=2*(cell+1)
    assert p.flash[addr]|p.flash[addr+1]<<8==p.sy['RAM_NEXT_HANDLER']
print('PASS: unchanged EXPORT-V2 capture and all paired trampoline tokens.')
