; ATmega4809 / Nano Every: SSD1306 128x32, open-drain software I2C.
; SDA=PA2/A4, SCL=PA3/A5, via 5V/3.3V level shifter.
; Two lines of 21 characters, 5x7 glyphs doubled vertically to 5x14.
; No framebuffer. Helpers clobber r16..r27 and Z; OLED-TYPE also r10..r13.
; Preserves engine r2:r3,
; Forth return pointer r4:r5 and data-stack pointer Y (except public stack ops).
.equ OLED_SDA_MASK = 0x04
.equ OLED_SCL_MASK = 0x08
.equ OLED_I2C_MASK = 0x0C

; Peripheral boundary: XT entries are reached by threaded jumps.
; Driver-local CALL/RET and PUSH/POP are permitted; Forth cell access is direct.
; Return to the engine through PUSH_CELL_NEXT.
MakeDef "OLED-INIT"
XT_OLED_INIT:
    call OLED_INITIALISE
    jmp OLED_PUSH_RESULT
MakeDef "OLED-CLR"
XT_OLED_CLR:
    call OLED_CLEAR
    jmp OLED_PUSH_RESULT
MakeDef "OLED-DEMO"
XT_OLED_DEMO:
    call OLED_DEMONSTRATE
    jmp OLED_PUSH_RESULT
MakeDef "OLED-EMIT"
XT_OLED_EMIT:
    ldi r16, high(data_stack)
    cpi YL, low(data_stack)
    cpc YH, r16
    brne OLED_EMIT_HAVE_CELL
    jmp OLED_STACK_ERROR
OLED_EMIT_HAVE_CELL:
    ld r25, -Y
    ld r24, -Y
    tst r25
    breq OLED_EMIT_BYTE
    jmp OLED_ARGUMENT_ERROR
OLED_EMIT_BYTE:
    call OLED_CHARACTER
    jmp OLED_PUSH_RESULT
; OLED-TYPE ( c-addr u -- flag ): SRAM bytes, compatible with S".
; r11:r10 is source pointer; r13:r12 remaining count. OLED_CHARACTER
; preserves these low registers while using X/Z and the upper registers.
MakeDef "OLED-TYPE"
XT_OLED_TYPE:
    ldi r16, high(data_stack)
    cpi YL, low(data_stack)
    cpc YH, r16
    brne OLED_TYPE_HAVE_LENGTH
    jmp OLED_STACK_ERROR
OLED_TYPE_HAVE_LENGTH:
    ld r25, -Y
    ld r24, -Y
    movw r12, r24
    ldi r16, high(data_stack)
    cpi YL, low(data_stack)
    cpc YH, r16
    brne OLED_TYPE_HAVE_ADDRESS
    jmp OLED_STACK_ERROR
OLED_TYPE_HAVE_ADDRESS:
    ld r25, -Y
    ld r24, -Y
    movw r10, r24
    call OLED_CHECK_READY
    brcc OLED_TYPE_READY
    jmp OLED_PUSH_RESULT
OLED_TYPE_READY:
    mov r16, r12
    or r16, r13
    brne OLED_TYPE_CHECK_RANGE
    jmp OLED_PUSH_RESULT          ; zero length: no read and no cursor change
OLED_TYPE_CHECK_RANGE:
    ; ATmega4809 SRAM is 0x2800..0x3FFF. End is exclusive, up to 0x4000.
    mov r18, r11
    cpi r18, 0x28
    brsh OLED_TYPE_START_VALID
    jmp OLED_ARGUMENT_ERROR
OLED_TYPE_START_VALID:
    movw r24, r10
    add r24, r12
    adc r25, r13
    brcc OLED_TYPE_SUM_VALID
    jmp OLED_ARGUMENT_ERROR
OLED_TYPE_SUM_VALID:
    cpi r25, 0x40
    brlo OLED_TYPE_LOOP
    breq OLED_TYPE_CHECK_LAST
    jmp OLED_ARGUMENT_ERROR
OLED_TYPE_CHECK_LAST:
    tst r24
    breq OLED_TYPE_LOOP
    jmp OLED_ARGUMENT_ERROR
OLED_TYPE_LOOP:
    movw XL, r10
    ld r24, X+
    movw r10, XL
    call OLED_CHARACTER
    brcc OLED_TYPE_CHAR_OK
    jmp OLED_PUSH_RESULT
OLED_TYPE_CHAR_OK:
    movw r24, r12
    sbiw r24, 1
    movw r12, r24
    mov r16, r12
    or r16, r13
    brne OLED_TYPE_LOOP
    jmp OLED_PUSH_RESULT

MakeDef "OLED-XY"
XT_OLED_XY:
    ldi r16, high(data_stack)
    cpi YL, low(data_stack)
    cpc YH, r16
    brne OLED_XY_HAVE_ROW
    jmp OLED_STACK_ERROR
OLED_XY_HAVE_ROW:
    ld r25, -Y
    ld r24, -Y
    movw r20, r24                ; preserve row while consuming column
    ldi r16, high(data_stack)
    cpi YL, low(data_stack)
    cpc YH, r16
    brne OLED_XY_HAVE_COL
    jmp OLED_STACK_ERROR
OLED_XY_HAVE_COL:
    ld r25, -Y
    ld r24, -Y
    tst r21
    breq OLED_XY_ROW_BYTE
    jmp OLED_ARGUMENT_ERROR
OLED_XY_ROW_BYTE:
    cpi r20, 2
    brlo OLED_XY_ROW_VALID
    jmp OLED_ARGUMENT_ERROR
OLED_XY_ROW_VALID:
    tst r25
    breq OLED_XY_COL_BYTE
    jmp OLED_ARGUMENT_ERROR
OLED_XY_COL_BYTE:
    cpi r24, 21
    brlo OLED_XY_COL_VALID
    jmp OLED_ARGUMENT_ERROR
OLED_XY_COL_VALID:
    push r24
    push r20
    call OLED_CHECK_READY
    pop r20
    pop r24
    brcc OLED_XY_READY
    jmp OLED_PUSH_RESULT
OLED_XY_READY:
    sts oled_x, r24
    sts oled_y, r20
    jmp OLED_PUSH_RESULT
MakeDef "OLED-ERR"
XT_OLED_ERR:
    lds r24, oled_error
    clr r25
    jmp OLED_PUSH_CELL
MakeDef "OLED-ADDR"
XT_OLED_ADDR:
    lds r24, oled_address
    clr r25
    jmp OLED_PUSH_CELL
OLED_STACK_ERROR:
    ldi r16, 5
    sts oled_error, r16
    ldi ZL, low(MSG_UNDER*2)
    ldi ZH, high(MSG_UNDER*2)
    ldi r24, low(OLED_PUSH_RESULT)
    ldi r25, high(OLED_PUSH_RESULT)
    jmp RADIO_ERROR_BURST
OLED_ARGUMENT_ERROR:
    ldi r16, 3
    sts oled_error, r16
OLED_PUSH_RESULT:
    clr r24
    clr r25
    lds r16, oled_error
    tst r16
    brne OLED_PUSH_CELL
    ser r24
    ser r25
OLED_PUSH_CELL:
    jmp PUSH_CELL_NEXT

OLED_CHECK_READY:
    clr r16
    sts oled_error, r16
    lds r16, oled_ready
    tst r16
    brne OLED_READY_OK
    ldi r16, 4
    sts oled_error, r16
    sec
    ret
OLED_READY_OK:
    clc
    ret

; Delay is intentionally conservative; line rates depend on actual CPU clock.
; DEC does not alter carry. This helper preserves r17..r31.
OLED_I2C_DELAY:
    ldi r16, 20
OLED_DELAY_LOOP:
    dec r16
    brne OLED_DELAY_LOOP
    ret
OLED_SDA_RELEASE:
    ldi r16, OLED_SDA_MASK
    sts PORTA_DIRCLR, r16
    call OLED_I2C_DELAY
    ret
OLED_SDA_LOW:
    ldi r16, OLED_SDA_MASK
    sts PORTA_DIRSET, r16
    call OLED_I2C_DELAY
    ret
OLED_SCL_LOW:
    ldi r16, OLED_SCL_MASK
    sts PORTA_DIRSET, r16
    call OLED_I2C_DELAY
    ret
OLED_SCL_HIGH:
    ldi r16, OLED_SCL_MASK
    sts PORTA_DIRCLR, r16
    ldi r18, 0xFF
    ldi r19, 0x03
OLED_SCL_WAIT:
    lds r16, PORTA_IN
    sbrc r16, 3
    rjmp OLED_SCL_IS_HIGH
    subi r18, 1
    sbci r19, 0
    brne OLED_SCL_WAIT
    ldi r16, 2
    sts oled_error, r16
    sec
    ret
OLED_SCL_IS_HIGH:
    call OLED_I2C_DELAY
    clc
    ret
OLED_I2C_START:
    call OLED_SDA_RELEASE
    call OLED_SCL_HIGH
    brcc OLED_START_CLOCK_OK
    ret
OLED_START_CLOCK_OK:
    lds r16, PORTA_IN
    sbrc r16, 2
    rjmp OLED_START_BUS_OK
    ldi r16, 2
    sts oled_error, r16
    sec
    ret
OLED_START_BUS_OK:
    call OLED_SDA_LOW
    call OLED_SCL_LOW
    clc
    ret
OLED_I2C_STOP:
    call OLED_SDA_LOW
    call OLED_SCL_HIGH
    ; Preserve SCL_HIGH's carry while releasing SDA, even on timeout.
    call OLED_SDA_RELEASE
    ret

; Write r24, MSB first, then sample ACK. Preserves r21..r31 and r24.
OLED_I2C_WRITE:
    mov r20, r24
    ldi r17, 8
OLED_WRITE_BIT:
    sbrs r20, 7
    rjmp OLED_WRITE_ZERO
    call OLED_SDA_RELEASE
    rjmp OLED_WRITE_CLOCK
OLED_WRITE_ZERO:
    call OLED_SDA_LOW
OLED_WRITE_CLOCK:
    call OLED_SCL_HIGH
    brcs OLED_WRITE_FAILED
    call OLED_SCL_LOW
    lsl r20
    dec r17
    brne OLED_WRITE_BIT
    call OLED_SDA_RELEASE
    call OLED_SCL_HIGH
    brcs OLED_WRITE_FAILED
    lds r16, PORTA_IN
    sbrc r16, 2
    rjmp OLED_WRITE_NACK
    call OLED_SCL_LOW
    clc
    ret
OLED_WRITE_NACK:
    call OLED_SCL_LOW
    ldi r16, 1
    sts oled_error, r16
    sec
    ret
OLED_WRITE_FAILED:
    call OLED_SCL_LOW
    call OLED_SDA_RELEASE
    sec
    ret

; Start a transaction: address from SRAM, control byte in r24 (00/40).
OLED_BEGIN:
    push r24
    call OLED_I2C_START
    brcs OLED_BEGIN_FAIL_POP
    lds r24, oled_address
    lsl r24
    call OLED_I2C_WRITE
    brcs OLED_BEGIN_FAIL_POP
    pop r24
    call OLED_I2C_WRITE
    ret
OLED_BEGIN_FAIL_POP:
    pop r24
    sec
    ret
OLED_FAIL_STOP:
    call OLED_I2C_STOP
    sec
    ret
OLED_COMMAND:
    push r24
    clr r24
    call OLED_BEGIN
    brcs OLED_COMMAND_FAIL_POP
    pop r24
    call OLED_I2C_WRITE
    brcs OLED_FAIL_STOP
    call OLED_I2C_STOP
    ret
OLED_COMMAND_FAIL_POP:
    pop r24
    jmp OLED_FAIL_STOP

; page in r22 (0..3), physical pixel column in r23 (0..127).
OLED_POSITION:
    clr r24
    call OLED_BEGIN
    brcs OLED_POSITION_FAIL
    mov r24, r22
    ori r24, 0xB0
    call OLED_I2C_WRITE
    brcs OLED_POSITION_FAIL
    mov r24, r23
    andi r24, 0x0F
    call OLED_I2C_WRITE
    brcs OLED_POSITION_FAIL
    mov r24, r23
    swap r24
    andi r24, 0x0F
    ori r24, 0x10
    call OLED_I2C_WRITE
    brcs OLED_POSITION_FAIL
    call OLED_I2C_STOP
    ret
OLED_POSITION_FAIL:
    jmp OLED_FAIL_STOP

OLED_INITIALISE:
    clr r16
    sts oled_ready, r16
    sts oled_error, r16
    sts oled_x, r16
    sts oled_y, r16
    ; Release both MCU pins connected to each A4/A5 header.
    sts PORTA_PIN2CTRL, r16
    sts PORTA_PIN3CTRL, r16
    sts PORTF_PIN2CTRL, r16
    sts PORTF_PIN3CTRL, r16
    ldi r16, OLED_I2C_MASK
    sts PORTA_OUTCLR, r16     ; output latches LOW; never drive HIGH
    sts PORTA_DIRCLR, r16
    sts PORTF_DIRCLR, r16
    ldi ticks, 20
    call DELAY_MS
    ldi r16, 0x3C
    sts oled_address, r16
    call OLED_PROBE
    brcc OLED_INIT_FOUND
    lds r16, oled_error
    cpi r16, 1               ; only try second address after a clean NACK
    breq OLED_INIT_TRY_SECOND
    sec
    ret
OLED_INIT_TRY_SECOND:
    clr r16
    sts oled_error, r16
    ldi r16, 0x3D
    sts oled_address, r16
    call OLED_PROBE
    brcc OLED_INIT_FOUND
    ret
OLED_INIT_FOUND:
    ldi ZL, low(OLED_INIT_BYTES*2)
    ldi ZH, high(OLED_INIT_BYTES*2)
    ldi r21, 26
    clr r24
    call OLED_BEGIN
    brcc OLED_INIT_COMMAND_LOOP
    jmp OLED_FAIL_STOP
OLED_INIT_COMMAND_LOOP:
    lpm r24, Z+
    call OLED_I2C_WRITE
    brcc OLED_INIT_COMMAND_NEXT
    jmp OLED_FAIL_STOP
OLED_INIT_COMMAND_NEXT:
    dec r21
    brne OLED_INIT_COMMAND_LOOP
    call OLED_I2C_STOP
    brcc OLED_INIT_CLEAR
    ret
OLED_INIT_CLEAR:
    ldi r16, 1
    sts oled_ready, r16
    call OLED_CLEAR
    brcc OLED_INIT_TURN_ON
    clr r16
    sts oled_ready, r16
    sec
    ret
OLED_INIT_TURN_ON:
    ldi r24, 0xAF
    call OLED_COMMAND
    brcc OLED_INIT_ON_OK
    clr r16
    sts oled_ready, r16
    sec
    ret
OLED_INIT_ON_OK:
    ret
OLED_PROBE:
    call OLED_I2C_START
    brcc OLED_PROBE_BUS_OK
    ret
OLED_PROBE_BUS_OK:
    lds r24, oled_address
    lsl r24
    call OLED_I2C_WRITE
    brcc OLED_PROBE_ACK
    jmp OLED_FAIL_STOP
OLED_PROBE_ACK:
    call OLED_I2C_STOP
    ret

OLED_CLEAR:
    call OLED_CHECK_READY
    brcc OLED_CLEAR_READY
    ret
OLED_CLEAR_READY:
    clr r22
OLED_CLEAR_PAGE:
    clr r23
    call OLED_POSITION
    brcc OLED_CLEAR_POSITIONED
    jmp OLED_FAIL_STOP
OLED_CLEAR_POSITIONED:
    ldi r24, 0x40
    call OLED_BEGIN
    brcc OLED_CLEAR_DATA
    jmp OLED_FAIL_STOP
OLED_CLEAR_DATA:
    ldi r21, 128
OLED_CLEAR_BYTE:
    clr r24
    call OLED_I2C_WRITE
    brcc OLED_CLEAR_BYTE_NEXT
    jmp OLED_FAIL_STOP
OLED_CLEAR_BYTE_NEXT:
    dec r21
    brne OLED_CLEAR_BYTE
    call OLED_I2C_STOP
    brcc OLED_CLEAR_PAGE_NEXT
    ret
OLED_CLEAR_PAGE_NEXT:
    inc r22
    cpi r22, 4
    brlo OLED_CLEAR_PAGE
    clr r16
    sts oled_x, r16
    sts oled_y, r16
    clc
    ret

; r24 ASCII. Lowercase maps to uppercase; unsupported characters map to '?'.
OLED_CHARACTER:
    push r24
    call OLED_CHECK_READY
    pop r24
    brcc OLED_CHAR_READY
    ret
OLED_CHAR_READY:
    cpi r24, 'a'
    brlo OLED_CHAR_NOT_LOWER
    cpi r24, 'z'+1
    brsh OLED_CHAR_NOT_LOWER
    subi r24, 32
OLED_CHAR_NOT_LOWER:
    cpi r24, 32
    brlo OLED_CHAR_QUESTION
    cpi r24, 96
    brlo OLED_CHAR_SUPPORTED
OLED_CHAR_QUESTION:
    ldi r24, '?'
OLED_CHAR_SUPPORTED:
    sts oled_char, r24
    clr r16
    sts oled_pass, r16
OLED_CHAR_PASS:
    lds r22, oled_y
    lsl r22
    lds r16, oled_pass
    add r22, r16
    lds r23, oled_x
    mov r16, r23
    lsl r23
    add r23, r16             ; x*3
    lsl r23                 ; x*6
    call OLED_POSITION
    brcc OLED_CHAR_POSITIONED
    jmp OLED_FAIL_STOP
OLED_CHAR_POSITIONED:
    ldi r24, 0x40
    call OLED_BEGIN
    brcc OLED_CHAR_FONT
    jmp OLED_FAIL_STOP
OLED_CHAR_FONT:
    lds r18, oled_char
    subi r18, 32
    clr r19
    movw ZL, r18
    lsl ZL
    rol ZH
    lsl ZL
    rol ZH
    add ZL, r18
    adc ZH, r19              ; glyph index*5
    subi ZL, low(-(OLED_FONT*2))
    sbci ZH, high(-(OLED_FONT*2))
    ldi r21, 5
OLED_CHAR_COLUMN:
    lpm r24, Z+
    lds r16, oled_pass
    tst r16
    breq OLED_CHAR_LOW_NIBBLE
    swap r24
OLED_CHAR_LOW_NIBBLE:
    andi r24, 0x0F
    push ZL
    push ZH
    ldi ZL, low(OLED_DOUBLE_NIBBLE*2)
    ldi ZH, high(OLED_DOUBLE_NIBBLE*2)
    add ZL, r24
    clr r16
    adc ZH, r16
    lpm r24, Z
    pop ZH
    pop ZL
    call OLED_I2C_WRITE
    brcc OLED_CHAR_COLUMN_NEXT
    jmp OLED_FAIL_STOP
OLED_CHAR_COLUMN_NEXT:
    dec r21
    brne OLED_CHAR_COLUMN
    clr r24                 ; blank inter-character column
    call OLED_I2C_WRITE
    brcc OLED_CHAR_STOP
    jmp OLED_FAIL_STOP
OLED_CHAR_STOP:
    call OLED_I2C_STOP
    brcc OLED_CHAR_PASS_NEXT
    ret
OLED_CHAR_PASS_NEXT:
    lds r16, oled_pass
    inc r16
    sts oled_pass, r16
    cpi r16, 2
    brsh OLED_CHAR_ADVANCE
    jmp OLED_CHAR_PASS
OLED_CHAR_ADVANCE:
    lds r16, oled_x
    inc r16
    cpi r16, 21
    brlo OLED_CHAR_SAVE_X
    clr r16
    lds r18, oled_y
    ldi r19, 1
    eor r18, r19
    sts oled_y, r18
OLED_CHAR_SAVE_X:
    sts oled_x, r16
    clc
    ret

OLED_DEMONSTRATE:
    call OLED_INITIALISE
    brcc OLED_DEMO_FIRST
    ret
OLED_DEMO_FIRST:
    ldi ZL, low(OLED_MESSAGE_ONE*2)
    ldi ZH, high(OLED_MESSAGE_ONE*2)
    call OLED_MESSAGE
    brcc OLED_DEMO_SECOND
    ret
OLED_DEMO_SECOND:
    clr r16
    sts oled_x, r16
    ldi r16, 1
    sts oled_y, r16
    ldi ZL, low(OLED_MESSAGE_TWO*2)
    ldi ZH, high(OLED_MESSAGE_TWO*2)
    call OLED_MESSAGE
    ret
OLED_MESSAGE:
    lpm r24, Z+
    tst r24
    breq OLED_MESSAGE_DONE
    push ZL
    push ZH
    call OLED_CHARACTER
    pop ZH
    pop ZL
    brcc OLED_MESSAGE
    ret
OLED_MESSAGE_DONE:
    clc
    ret

OLED_INIT_BYTES:
    .db 0xAE,0xD5,0x80,0xA8,0x1F,0xD3,0x00,0x40,0x8D,0x14,0x20,0x02,0xA1,0xC8,0xDA,0x02,0x81,0x7F,0xD9,0xF1,0xDB,0x20,0xA4,0xA6,0x2E,0xE3
OLED_DOUBLE_NIBBLE:
    .db 0,3,12,15,48,51,60,63,192,195,204,207,240,243,252,255
OLED_MESSAGE_ONE:
    .db "RODDA FORTH",0
OLED_MESSAGE_TWO:
    .db "DISPLAY READY",0
; FONT appended below by the preparation script. Five columns per glyph;
; every .db line has an even byte count to avoid AVRASM2 inter-glyph padding.

OLED_FONT:
    .db 0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x5F,0x00,0x00,0x00,0x07,0x00,0x07,0x00,0x12,0x3F,0x12,0x3F,0x12
    .db 0x24,0x2A,0x7F,0x2A,0x12,0x13,0x0B,0x34,0x32,0x01,0x36,0x49,0x55,0x22,0x50,0x00,0x04,0x03,0x00,0x00
    .db 0x00,0x1C,0x22,0x41,0x00,0x00,0x41,0x22,0x1C,0x00,0x2A,0x1C,0x3E,0x1C,0x2A,0x08,0x08,0x3E,0x08,0x08
    .db 0x00,0x40,0x30,0x00,0x00,0x08,0x08,0x08,0x08,0x08,0x00,0x00,0x60,0x00,0x00,0x40,0x30,0x08,0x06,0x01
    .db 0x3E,0x51,0x49,0x45,0x3E,0x00,0x42,0x7F,0x40,0x00,0x42,0x61,0x51,0x49,0x46,0x41,0x49,0x49,0x49,0x36
    .db 0x18,0x14,0x12,0x7F,0x10,0x4F,0x49,0x49,0x49,0x31,0x3E,0x49,0x49,0x49,0x30,0x01,0x71,0x09,0x05,0x03
    .db 0x36,0x49,0x49,0x49,0x36,0x06,0x49,0x49,0x49,0x3E,0x00,0x00,0x36,0x00,0x00,0x00,0x40,0x36,0x00,0x00
    .db 0x08,0x14,0x22,0x41,0x00,0x14,0x14,0x14,0x14,0x14,0x00,0x41,0x22,0x14,0x08,0x02,0x01,0x51,0x09,0x06
    .db 0x3E,0x41,0x5D,0x55,0x1E,0x7E,0x09,0x09,0x09,0x7E,0x7F,0x49,0x49,0x49,0x36,0x3E,0x41,0x41,0x41,0x41
    .db 0x7F,0x41,0x41,0x41,0x3E,0x7F,0x49,0x49,0x49,0x41,0x7F,0x09,0x09,0x09,0x01,0x3E,0x41,0x49,0x49,0x79
    .db 0x7F,0x08,0x08,0x08,0x7F,0x41,0x41,0x7F,0x41,0x41,0x30,0x40,0x41,0x3F,0x01,0x7F,0x08,0x14,0x22,0x41
    .db 0x7F,0x40,0x40,0x40,0x40,0x7F,0x02,0x0C,0x02,0x7F,0x7F,0x02,0x04,0x08,0x7F,0x3E,0x41,0x41,0x41,0x3E
    .db 0x7F,0x09,0x09,0x09,0x06,0x3E,0x41,0x51,0x21,0x5E,0x7F,0x09,0x19,0x29,0x46,0x46,0x49,0x49,0x49,0x31
    .db 0x01,0x01,0x7F,0x01,0x01,0x3F,0x40,0x40,0x40,0x3F,0x1F,0x20,0x40,0x20,0x1F,0x7F,0x20,0x18,0x20,0x7F
    .db 0x63,0x14,0x08,0x14,0x63,0x03,0x04,0x78,0x04,0x03,0x61,0x51,0x49,0x45,0x43,0x00,0x7F,0x41,0x41,0x00
    .db 0x01,0x06,0x08,0x30,0x40,0x00,0x41,0x41,0x7F,0x00,0x04,0x02,0x01,0x02,0x04,0x40,0x40,0x40,0x40,0x40
