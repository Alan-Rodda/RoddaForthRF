; D9=PB0=TCA0 WO0. Dedicated hardware 50 Hz single-slope PWM.
; No interrupts, software pulse loop, global clock changes or Arduino runtime.
; Command range 900..2100 us; centre 1500 us.
; TCA0 is owned exclusively by this driver. CMP1/2 remain disabled (K4=PB2).
; Register offsets: ATmega4808/4809 DS40002173C sections 6.5.6, 15, 20.
.equ SV_CTRLA = 0x0A00
.equ SV_CTRLB = 0x0A01
.equ SV_CTRLD = 0x0A03
.equ SV_CTRLESET = 0x0A05
.equ SV_CNT = 0x0A20
.equ SV_PER = 0x0A26
.equ SV_CMP0 = 0x0A28
.equ SV_CMP0BUF = 0x0A38
.equ SV_MCLKCTRLA = 0x0060
.equ SV_MCLKCTRLB = 0x0061
.equ SV_OSCCFG = 0x1282
.equ SV_TCAROUTEA = 0x05E4

; Peripheral boundary: threaded entry, driver-local calls, direct result continuation.
MakeDef "SERVO-INIT"
XT_SERVO_INIT:
    call SERVO_STOP
    ; Only OSC20M (16/20 MHz fuse selection) is supported.
    lds r16, SV_MCLKCTRLA
    andi r16, 0x03
    breq SERVO_CLOCK_SOURCE_OK
    jmp SERVO_FALSE
SERVO_CLOCK_SOURCE_OK:
    lds r16, SV_OSCCFG
    andi r16, 0x03
    cpi r16, 1
    breq SERVO_FREQ_OK
    cpi r16, 2
    breq SERVO_FREQ_OK
    jmp SERVO_FALSE
SERVO_FREQ_OK:
    sts servo_freq, r16
    ldi r20, 1
    lds r16, SV_MCLKCTRLB
    sbrs r16, 0
    rjmp SERVO_DIV_OK
    lsr r16
    andi r16, 0x0F
    ldi ZL, low(SERVO_DIV_TABLE*2)
    ldi ZH, high(SERVO_DIV_TABLE*2)
    add ZL, r16
    ldi r16, 0
    adc ZH, r16
    lpm r20, Z
    tst r20
    brne SERVO_DIV_OK
    jmp SERVO_FALSE
SERVO_DIV_OK:
    sts servo_div, r20
    ; Stopped timer: reset all TCA state, including pending buffers/split mode.
    ldi r16, 0
    sts SV_CTRLD, r16
    ldi r16, 0x0C
    sts SV_CTRLESET, r16
    ; Route WO0 to PB0 without changing other peripheral routes.
    lds r16, SV_TCAROUTEA
    andi r16, 0xF8
    ori r16, 1
    sts SV_TCAROUTEA, r16
    ldi r16, 0
    sts PORTB_PIN0CTRL, r16
    ldi r16, 1
    sts PORTB_OUTCLR, r16
    sts PORTB_DIRSET, r16
    ; Timer clock = CLK_PER/8; period = (40000 or 50000)/CPU divider.
    ldi r24, low(40000)
    ldi r25, high(40000)
    lds r16, servo_freq
    cpi r16, 1
    breq SERVO_PERIOD_READY
    ldi r24, low(50000)
    ldi r25, high(50000)
SERVO_PERIOD_READY:
    call SERVO_DIVIDE
    sbiw r24, 1
    ; megaAVR 0-series 16-bit writes: LOW first, HIGH commits.
    sts SV_PER, r24
    sts SV_PER+1, r25
    ldi r24, low(1500)
    ldi r25, high(1500)
    sts servo_us, r24
    sts servo_us+1, r25
    call SERVO_TICKS
    sts SV_CMP0, r24
    sts SV_CMP0+1, r25
    ldi r16, 0
    sts SV_CNT, r16
    sts SV_CNT+1, r16
    ldi r16, 0x13       ; CMP0EN only, WGMODE=SINGLESLOPE
    sts SV_CTRLB, r16
    ldi r16, 0x07       ; CLKSEL=DIV8 (3), ENABLE=1
    sts SV_CTRLA, r16
    ldi r16, 1
    sts servo_ready, r16
    jmp SERVO_TRUE

MakeDef "SERVO-US"
XT_SERVO_US:
    ldi r16, high(data_stack)
    cpi YL, low(data_stack)
    cpc YH, r16
    brne SERVO_US_HAVE_ARG
    ldi ZL, low(MSG_UNDER*2)
    ldi ZH, high(MSG_UNDER*2)
    ldi r24, low(SERVO_FALSE)
    ldi r25, high(SERVO_FALSE)
    jmp RADIO_ERROR_BURST
SERVO_US_HAVE_ARG:
    ld r25, -Y
    ld r24, -Y
    ; Unsigned range check rejects negative cells as well.
    cpi r24, low(900)
    ldi r16, high(900)
    cpc r25, r16
    brsh SERVO_US_MIN_OK
    jmp SERVO_FALSE
SERVO_US_MIN_OK:
    cpi r24, low(2101)
    ldi r16, high(2101)
    cpc r25, r16
    brlo SERVO_US_RANGE_OK
    jmp SERVO_FALSE
SERVO_US_RANGE_OK:
    lds r16, servo_ready
    tst r16
    brne SERVO_US_READY
    jmp SERVO_FALSE
SERVO_US_READY:
    sts servo_us, r24
    sts servo_us+1, r25
    call SERVO_TICKS
    ; Double buffer applies the complete pulse at the next frame boundary.
    sts SV_CMP0BUF, r24
    sts SV_CMP0BUF+1, r25
    jmp SERVO_TRUE

MakeDef "SERVO@"
XT_SERVO_FETCH:
    lds r24, servo_us
    lds r25, servo_us+1
    jmp SERVO_PUSH

MakeDef "SERVO-OFF"
XT_SERVO_OFF:
    call SERVO_STOP
SERVO_TRUE:
    ser r24
    ser r25
    rjmp SERVO_PUSH
SERVO_FALSE:
    clr r24
    clr r25
SERVO_PUSH:
    jmp PUSH_CELL_NEXT

SERVO_STOP:
    ldi r16, 0
    sts SV_CTRLA, r16
    sts SV_CTRLB, r16
    sts servo_ready, r16
    sts servo_us, r16
    sts servo_us+1, r16
    ; Preload low: disabling the peripheral hands PB0 to its low GPIO latch.
    ldi r16, 1
    sts PORTB_OUTCLR, r16
    ret

; us in r25:r24 -> timer ticks, respecting the clock captured at INIT.
; Clobbers r16/r18..r25/Z only; engine IP/return pointer/Y remain intact.
SERVO_TICKS:
    movw r22, r24
    lsl r24
    rol r25
    lds r16, servo_freq
    cpi r16, 1
    breq SERVO_TICKS_DIV
    lsr r23
    ror r22
    add r24, r22
    adc r25, r23
SERVO_TICKS_DIV:
    lds r20, servo_div
    rjmp SERVO_DIVIDE

; Unsigned 16/8 quotient. Divider is validated nonzero at INIT.
; Bounded: at most 50000 subtractions at INIT, 5250 on a pulse update.
SERVO_DIVIDE:
    clr r18
    clr r19
SERVO_DIV_LOOP:
    tst r25
    brne SERVO_DIV_SUB
    cp r24, r20
    brlo SERVO_DIV_DONE
SERVO_DIV_SUB:
    sub r24, r20
    sbci r25, 0
    subi r18, 0xFF
    sbci r19, 0xFF
    rjmp SERVO_DIV_LOOP
SERVO_DIV_DONE:
    movw r24, r18
    ret

SERVO_DIV_TABLE:
    .db 2,4,8,16,32,64,0,0,6,10,12,24,48,0,0,0
