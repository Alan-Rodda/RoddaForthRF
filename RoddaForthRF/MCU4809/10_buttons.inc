; Passive four-key module: each switch connects Kx to common GND.
; K1=D6/PF4, K2=D3/PF5, K3=D4/PC6, K4=D5/PB2.
; Direct MCU inputs with internal pull-ups; NO level shifter/VCC connection.
; Raw state only: pressed bits K1=1, K2=2, K3=4, K4=8.
; D2/PA0 is reserved for nRF24 IRQ and is not touched here.
; No timer, interrupt, debounce state or SRAM allocation is added.

MakeDef "KEYS-INIT"
XT_KEYS_INIT:
    ; Release only the four button pins; preserve neighbouring radio/OLED pins.
    ldi r16, 0x30
    sts PORTF_DIRCLR, r16
    ldi r16, 0x40
    sts PORTC_DIRCLR, r16
    ldi r16, 0x04
    sts PORTB_DIRCLR, r16
    ; PINnCTRL: PULLUPEN=bit 3, ISC=0 (interrupt disabled, input enabled).
    ldi r16, 0x08
    sts PORTF_PIN4CTRL, r16
    sts PORTF_PIN5CTRL, r16
    sts PORTC_PIN6CTRL, r16
    sts PORTB_PIN2CTRL, r16
    ser r24
    ser r25
    jmp KEYS_PUSH_RESULT

MakeDef "KEYS@"
XT_KEYS_FETCH:
    ; Read active-low pins into an active-high four-bit mask.
    clr r24
    clr r25
    lds r16, PORTF_IN
    sbrs r16, 4
    ori r24, 1
    lds r16, PORTF_IN
    sbrs r16, 5
    ori r24, 2
    lds r16, PORTC_IN
    sbrs r16, 6
    ori r24, 4
    lds r16, PORTB_IN
    sbrs r16, 2
    ori r24, 8
KEYS_PUSH_RESULT:
    jmp PUSH_CELL_NEXT
