"""Execute the actual servo assembly using the existing instruction VM.
Not an AVRASM2 build, electrical test, or validation of oscillator calibration.
"""
from verify_oled import Project, VM

p = Project()

class ServoVM(VM):
    def __init__(self, freq=2, ctrlb=0, source=0):
        super().__init__(p)
        self.sy.update(PORTB_OUTCLR=0x426, PORTB_DIRSET=0x421, PORTB_PIN0CTRL=0x430)
        self.mem[0x60] = source
        self.mem[0x61] = ctrlb
        self.mem[0x1282] = freq
        self.mem[0x5e4] = 0xa0
        self.mem[0xa03] = 1  # dirty prior split-mode state must be cleared
        self.mem[0xa0a] = 0x71
        self.trace = []
        self.pending_low = None
        self.active_cmp = 0
        self.buffer_cmp = None
    def write(self, s, v):
        addr = self.e(s)
        self.trace.append((addr, v))
        if addr == 0xa05 and v == 12:
            assert self.mem[0xa03] == 0, 'switch to normal mode before RESET command'
            self.mem[0xa00:0xa40] = bytes(64)
            self.buffer_cmp = None
        if addr in (0xa20, 0xa26, 0xa28, 0xa38):
            self.pending_low = (addr, v)
        if addr in (0xa21, 0xa27, 0xa29, 0xa39):
            assert self.pending_low and self.pending_low[0] == addr-1, 'LOW must precede HIGH'
            value = self.pending_low[1] | (v << 8)
            if addr == 0xa29: self.active_cmp = value
            if addr == 0xa39: self.buffer_cmp = value
            self.pending_low = None
        super().write(s, v)
    def cell(self, addr):
        return self.mem[addr] | (self.mem[addr+1] << 8)
    def frame_bottom(self):
        if self.buffer_cmp is not None:
            self.active_cmp = self.buffer_cmp
            self.buffer_cmp = None

settings = [(0,1)] + [(1|(i<<1),d) for i,d in enumerate([2,4,8,16,32,64,0,0,6,10,12,24,48,0,0,0]) if d]
cases = 0
for freq in (1,2):
    for ctrlb,divider in settings:
        v = ServoVM(freq, ctrlb).run('XT_SERVO_INIT')
        assert v.forth == [65535]
        assert v.mem[p.sy['servo_ready']] == 1
        assert v.cell(p.sy['servo_us']) == 1500
        assert v.mem[0xa00] == 7 and v.mem[0xa01] == 0x13
        assert v.mem[0xa03] == 0 and v.mem[0xa0a] == 0 and v.mem[0xa09] == 0
        assert v.mem[0x5e4] == 0xa1
        assert v.cell(0xa26)+1 == (40000 if freq == 1 else 50000)//divider
        assert v.active_cmp == (3000 if freq == 1 else 3750)//divider
        assert not any(a in (0x60,0x61,0x1282) for a,_ in v.trace), 'must not change CPU clock/fuses'
        allowed = set(range(0xa00,0xa40)) | {0x421,0x426,0x430,0x5e4} | set(range(p.sy['servo_ready'],p.sy['servo_us']+2))
        assert all(a in allowed for a,_ in v.trace), 'unrelated GPIO write'
        for us in (900,901,1000,1250,1499,1500,1501,1750,2000,2099,2100):
            v.forth = [us]
            old_cmp = v.active_cmp
            v.run('XT_SERVO_US')
            assert v.forth == [65535]
            expected = (us*2 if freq == 1 else us*2+us//2)//divider
            assert v.buffer_cmp == expected and v.active_cmp == old_cmp
            v.frame_bottom()
            assert v.active_cmp == expected
            v.forth = []
            v.run('XT_SERVO_FETCH')
            assert v.forth == [us]
            cases += 1
        for invalid in (0,1,899,2101,32767,65535):
            before = len(v.trace)
            v.forth = [invalid]
            v.run('XT_SERVO_US')
            assert v.forth == [0] and len(v.trace) == before
        v.forth = []
        v.run('XT_SERVO_US')
        assert v.forth == [0] and v.under == 1
        v.forth = []
        v.run('XT_SERVO_OFF')
        assert v.forth == [65535] and v.mem[0xa00] == v.mem[0xa01] == 0
        assert v.cell(p.sy['servo_us']) == 0
        v.forth = [1500]
        v.run('XT_SERVO_US')
        assert v.forth == [0]
        v.forth = []
        v.run('XT_SERVO_INIT')
        assert v.forth == [65535] and v.cell(p.sy['servo_us']) == 1500

for kwargs in ({'source':1},{'source':2},{'source':3},{'freq':0},{'freq':3},{'ctrlb':13},{'ctrlb':15},{'ctrlb':27}):
    v = ServoVM(**kwargs).run('XT_SERVO_INIT')
    assert v.forth == [0] and v.mem[0xa00] == v.mem[0xa01] == 0
    assert not v.mem[p.sy['servo_ready']]

v=ServoVM();v.forth=[1500];v.run('XT_SERVO_US');assert v.forth==[0]
print(f'PASS: {cases} pulse/clock cases; 16/20MHz, all 12 valid CPU dividers, range/underflow/off/reinit, engine registers, GPIO isolation, low-first 16-bit writes and buffered updates.')
print('Hardware PWM waveform and real AVRASM2 build still require target validation.')
