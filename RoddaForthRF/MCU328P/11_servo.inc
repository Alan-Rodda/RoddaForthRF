; ATmega328P 16 MHz, D9/PB1/OC1A, Timer1 Fast PWM mode 14.
; Prescaler 8, ICR1=39999, 50 Hz, 2 ticks/us. No interrupts.
MakeDef "SERVO-INIT"
XT_SERVO_INIT:
    call SERVO_STOP
    cbi PORTB, 1
    sbi DDRB, 1
    ldi r16, high(39999)
    sts ICR1H, r16
    ldi r16, low(39999)
    sts ICR1L, r16
    ldi r24, low(1500)
    ldi r25, high(1500)
    call SERVO_SET_WIDTH
    clr r16
    sts TCNT1H, r16
    sts TCNT1L, r16
    sts TIMSK1, r16
    ldi r16, 0x82 ; COM1A1, WGM11
    sts TCCR1A, r16
    ldi r16, 0x1A ; WGM13:12, CS11
    sts TCCR1B, r16
    ldi r16, 1
    sts servo_ready, r16
    rjmp SERVO_TRUE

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
    cpi r24, low(900)
    ldi r16, high(900)
    cpc r25, r16
    brlo SERVO_FALSE
    cpi r24, low(2101)
    ldi r16, high(2101)
    cpc r25, r16
    brsh SERVO_FALSE
    lds r16, servo_ready
    tst r16
    breq SERVO_FALSE
    call SERVO_SET_WIDTH
    rjmp SERVO_TRUE

MakeDef "SERVO@"
XT_SERVO_FETCH:
    lds r24, servo_us
    lds r25, servo_us+1
    jmp PUSH_CELL_NEXT

MakeDef "SERVO-OFF"
XT_SERVO_OFF:
    call SERVO_STOP
SERVO_TRUE:
    ser r24
    ser r25
    jmp PUSH_CELL_NEXT
SERVO_FALSE:
    clr r24
    clr r25
    jmp PUSH_CELL_NEXT

SERVO_STOP:
    cbi PORTB, 1
    clr r16
    sts TCCR1B, r16
    sts TCCR1A, r16
    sts servo_ready, r16
    sts servo_us, r16
    sts servo_us+1, r16
    ret

SERVO_SET_WIDTH:
    sts servo_us, r24
    sts servo_us+1, r25
    lsl r24
    rol r25
    ; Classic AVR 16-bit timer writes: high first, low commits.
    sts OCR1AH, r25
    sts OCR1AL, r24
    ret
