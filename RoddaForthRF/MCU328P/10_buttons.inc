; Passive active-low buttons, common GND, internal pull-ups.
; K1=D6/PD6, K2=D3/PD3, K3=D4/PD4, K4=D5/PD5.
; No SRAM, timer, interrupts or debounce state.
MakeDef "KEYS-INIT"
XT_KEYS_INIT:
    call KEYS_INIT_HARDWARE
    ser r24
    ser r25
    jmp PUSH_CELL_NEXT

KEYS_INIT_HARDWARE:
    cbi DDRD, 6
    cbi DDRD, 3
    cbi DDRD, 4
    cbi DDRD, 5
    sbi PORTD, 6
    sbi PORTD, 3
    sbi PORTD, 4
    sbi PORTD, 5
    ret

MakeDef "KEYS@"
XT_KEYS_FETCH:
    clr r24
    clr r25
    in r16, PIND
    sbrs r16, 6
    ori r24, 1
    sbrs r16, 3
    ori r24, 2
    sbrs r16, 4
    ori r24, 4
    sbrs r16, 5
    ori r24, 8
    jmp PUSH_CELL_NEXT
