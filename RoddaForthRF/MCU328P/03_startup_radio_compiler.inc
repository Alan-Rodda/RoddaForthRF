.org FLASH_STARTUP_ORG
RESET:
.if TARGET_MCU == 328
    ; ATmega328P reset starts with interrupts disabled; keep that explicit.
    cli
    clr r1                    ; GCC/AVR convention: dedicated zero register
.endif
    ldi temp, high(RAMEND)
.if TARGET_MCU == 4809
    out CPU_SPH, temp
    ldi temp, low(RAMEND)
    out CPU_SPL, temp
.else
    out SPH, temp
    ldi temp, low(RAMEND)
    out SPL, temp
.endif
    clr temp
    sts rx_head, temp
    sts rx_tail, temp
    sts tx_head, temp
    sts tx_tail, temp
    sts rx_overflow, temp
    sts rx_seq_valid, temp
    sts rx_last_seq, temp
    sts rx_pending_seq, temp
    sts rx_pending_type, temp
    sts rx_pending_len, temp
    sts rx_payload_width, temp
    sts tx_overflow, temp
    sts tib_len, temp
    sts parse_pos, temp
    sts stack_depth, temp
    sts compile_loop_depth, temp
    ldi r28, low(data_stack)
    ldi r29, high(data_stack)
    ldi temp, low(return_stack)
    mov FRP_L, temp
    ldi temp, high(return_stack)
    mov FRP_H, temp
    clr temp
    mov r2, temp
    mov r3, temp
    call INIT_RAM_DICTIONARY
    call RADIO_HW_INIT
    ldi ticks, 20
    call DELAY_MS
    ldi regnum, 0x00
    ldi value, 0x0C
    call WRITE_REG
    ldi regnum, 0x01
    ldi value, 0x03
    call WRITE_REG
    ldi regnum, 0x02
    ldi value, 0x03
    call WRITE_REG
    ldi regnum, 0x03
    ldi value, 0x03
    call WRITE_REG
    ldi regnum, 0x04
    ldi value, 0xFF
    call WRITE_REG
    ldi regnum, 0x05
    ldi value, 76
    call WRITE_REG
    ldi regnum, 0x06
    ldi value, 0x26
    call WRITE_REG
    ; Enable dynamic payloads for pipes 0 and 1 (both directions).
    ; FEATURE.EN_DPL=1; DYNPD.DPL_P0|DPL_P1=3.
    ldi regnum, 0x1D
    ldi value, 0x04
    call WRITE_REG
    ldi regnum, 0x1C
    ldi value, 0x03
    call WRITE_REG
    ldi regnum, 0x11
    ldi value, 1
    call WRITE_REG
    ; Dynamic payloads override static RX_PW settings for enabled pipes.
    ldi regnum, 0x12
    ldi value, 4
    call WRITE_REG
    ldi regnum, 0x10
    ldi ZH, high(ADDRESS_TX*2)
    ldi ZL, low(ADDRESS_TX*2)
    call WRITE_ADDRESS
    ldi regnum, 0x0A
    ldi ZH, high(ADDRESS_TX*2)
    ldi ZL, low(ADDRESS_TX*2)
    call WRITE_ADDRESS
    ldi regnum, 0x0B
    ldi ZH, high(ADDRESS_RX*2)
    ldi ZL, low(ADDRESS_RX*2)
    call WRITE_ADDRESS
    ldi regnum, 0x07
    ldi value, 0x70
    call WRITE_REG
    ldi temp, 0xE1
    call COMMAND
    ldi temp, 0xE2
    call COMMAND
    ldi regnum, 0x00
    ldi value, 0x0F
    call WRITE_REG
    ldi ticks, 5
    call DELAY_MS
    call CE_HIGH

    ; Send greeting in a single PTX session, 1 ms per byte.
    ldi ZH, high(MESSAGE*2)
    ldi ZL, low(MESSAGE*2)
    rcall PRINT_FLASH

MAIN:
    rcall RADIO_RX_SERVICE
    rcall RX_DEQUEUE
    brcs MAIN
    ; ASCII character is a direct index into the 128-byte Flash table.
    ; Offsets in the table are signed Flash WORD offsets from KEY_HANDLER_BASE.
    ; Reject non-ASCII values before indexing.
    sbrc char, 7
    rjmp MAIN
    ldi ZL, low(KEY_ACTION_TABLE*2)
    ldi ZH, high(KEY_ACTION_TABLE*2)
    add ZL, char
    clr r19
    adc ZH, r19
    lpm r18, Z
    clr r19
    sbrc r18, 7
    ser r19
    ldi ZL, low(KEY_HANDLER_BASE)
    ldi ZH, high(KEY_HANDLER_BASE)
    add ZL, r18
    adc ZH, r19
    ijmp

KEY_HANDLER_BASE:
KEY_PRINTABLE:
    lds temp, tib_len
    cpi temp, 254
    brsh MAIN
    ; Save input while radio switches to TX and back.
    push char
    rcall RADIO_SEND
    pop char
    lds temp, tib_len
    ldi r26, low(tib)
    ldi r27, high(tib)
    add r26, temp
    clr r19
    adc r27, r19
    st X, char
    inc temp
    sts tib_len, temp
    rjmp MAIN
KEY_BACKSPACE:
    lds temp, tib_len
    tst temp
    breq MAIN
    dec temp
    sts tib_len, temp
    ; PC terminal performs visual erase for a single echoed backspace.
    ldi char, 8
    rcall RADIO_SEND
    rjmp MAIN
KEY_LINE_READY:
    ldi char, 13
    rcall RADIO_SEND
    ldi char, 10
    rcall RADIO_SEND
    lds temp, tib_len
    ldi r26, low(tib)
    ldi r27, high(tib)
    add r26, temp
    clr r19
    adc r27, r19
    st X, r19
    clr temp
    sts parse_pos, temp
    rcall INTERPRET_LINE
    clr temp
    sts tib_len, temp
    ; Every completed input line gets a response. While compiling, use
    ; a continuation marker instead of the interpret-mode " ok" prompt.
    lds temp, compile_mode
    tst temp
    breq KEY_PRINT_OK
    ; Silent end-of-line signal for the terminal while compiling.
    ; 0x1E is reserved for this purpose (0x06 is radio application ACK).
    ldi char, 0x1E
    rcall RADIO_SEND
    rjmp MAIN
KEY_PRINT_OK:
    ldi ZL, low(MSG_OK*2)
    ldi ZH, high(MSG_OK*2)
KEY_PRINT_STATUS:
    rcall PRINT_FLASH
    rjmp MAIN

KEY_IGNORE:
    rjmp MAIN

; 1:1 ASCII-indexed dispatch: entry N describes ASCII N.
; Each byte is a signed relative FLASH WORD offset from KEY_HANDLER_BASE.
; Grouping handlers close to the base keeps every offset within +/-127.
KEY_ACTION_TABLE:
    .db KEY_IGNORE - KEY_HANDLER_BASE, KEY_IGNORE - KEY_HANDLER_BASE ; ASCII 0, 1
    .db KEY_IGNORE - KEY_HANDLER_BASE, KEY_IGNORE - KEY_HANDLER_BASE ; ASCII 2, 3
    .db KEY_IGNORE - KEY_HANDLER_BASE, KEY_IGNORE - KEY_HANDLER_BASE ; ASCII 4, 5
    .db KEY_IGNORE - KEY_HANDLER_BASE, KEY_IGNORE - KEY_HANDLER_BASE ; ASCII 6, 7
    .db KEY_BACKSPACE - KEY_HANDLER_BASE, KEY_IGNORE - KEY_HANDLER_BASE ; ASCII 8, 9
    .db KEY_IGNORE - KEY_HANDLER_BASE, KEY_IGNORE - KEY_HANDLER_BASE ; ASCII 10, 11
    .db KEY_IGNORE - KEY_HANDLER_BASE, KEY_LINE_READY - KEY_HANDLER_BASE ; ASCII 12, 13
    .db KEY_IGNORE - KEY_HANDLER_BASE, KEY_IGNORE - KEY_HANDLER_BASE ; ASCII 14, 15
    .db KEY_IGNORE - KEY_HANDLER_BASE, KEY_IGNORE - KEY_HANDLER_BASE ; ASCII 16, 17
    .db KEY_IGNORE - KEY_HANDLER_BASE, KEY_IGNORE - KEY_HANDLER_BASE ; ASCII 18, 19
    .db KEY_IGNORE - KEY_HANDLER_BASE, KEY_IGNORE - KEY_HANDLER_BASE ; ASCII 20, 21
    .db KEY_IGNORE - KEY_HANDLER_BASE, KEY_IGNORE - KEY_HANDLER_BASE ; ASCII 22, 23
    .db KEY_IGNORE - KEY_HANDLER_BASE, KEY_IGNORE - KEY_HANDLER_BASE ; ASCII 24, 25
    .db KEY_IGNORE - KEY_HANDLER_BASE, KEY_IGNORE - KEY_HANDLER_BASE ; ASCII 26, 27
    .db KEY_IGNORE - KEY_HANDLER_BASE, KEY_IGNORE - KEY_HANDLER_BASE ; ASCII 28, 29
    .db KEY_IGNORE - KEY_HANDLER_BASE, KEY_IGNORE - KEY_HANDLER_BASE ; ASCII 30, 31
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 32, 33
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 34, 35
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 36, 37
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 38, 39
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 40, 41
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 42, 43
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 44, 45
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 46, 47
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 48, 49
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 50, 51
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 52, 53
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 54, 55
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 56, 57
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 58, 59
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 60, 61
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 62, 63
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 64, 65
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 66, 67
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 68, 69
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 70, 71
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 72, 73
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 74, 75
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 76, 77
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 78, 79
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 80, 81
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 82, 83
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 84, 85
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 86, 87
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 88, 89
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 90, 91
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 92, 93
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 94, 95
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 96, 97
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 98, 99
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 100, 101
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 102, 103
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 104, 105
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 106, 107
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 108, 109
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 110, 111
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 112, 113
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 114, 115
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 116, 117
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 118, 119
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 120, 121
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 122, 123
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_PRINTABLE - KEY_HANDLER_BASE ; ASCII 124, 125
    .db KEY_PRINTABLE - KEY_HANDLER_BASE, KEY_BACKSPACE - KEY_HANDLER_BASE ; ASCII 126, 127

RADIO_RX_SERVICE:
    ; Dynamic payload: obtain actual width before reading R_RX_PAYLOAD.
    ldi regnum, 0x17
    rcall READ_REG
    sbrc temp, 0
    ret
    call CSN_LOW
    ldi temp, 0x60             ; R_RX_PL_WID
    call SPI_BYTE
    ldi temp, 0xFF
    call SPI_BYTE
    sts rx_payload_width, temp
    call CSN_HIGH
    ; Valid packets are 3..19 bytes (reset is 3, data 4..19).
    cpi temp, 3
    brsh RX_BAD_WIDTH_OVER_1
	jmp RX_BAD_WIDTH
RX_BAD_WIDTH_OVER_1:
    cpi temp, 20
    brlo RX_BAD_WIDTH_OVER_2
	jmp RX_BAD_WIDTH
RX_BAD_WIDTH_OVER_2:
    rcall CSN_LOW
    ldi temp, 0x61             ; R_RX_PAYLOAD
    rcall SPI_BYTE
    ldi temp, 0xFF
    rcall SPI_BYTE
    sts rx_pending_type, temp
    ldi temp, 0xFF
    rcall SPI_BYTE
    sts rx_pending_len, temp
    ldi temp, 0xFF
    rcall SPI_BYTE
    sts rx_pending_seq, temp
    ; Read exactly width-3 data bytes, whether header is valid or not.
    lds count, rx_payload_width
    subi count, 3
    ldi ZL, low(rx_packet_buf)
    ldi ZH, high(rx_packet_buf)
RX_PAYLOAD_READ:
    tst count
    breq RX_PAYLOAD_DONE
    ldi temp, 0xFF
    rcall SPI_BYTE
    st Z+, temp
    dec count
    rjmp RX_PAYLOAD_READ
RX_PAYLOAD_DONE:
    rcall CSN_HIGH
    ldi regnum, 0x07
    ldi value, 0x40
    rcall WRITE_REG
    lds temp, rx_pending_type
    cpi temp, 2
    brne RX_NOT_RESET
    rjmp RX_SESSION_RESET
RX_NOT_RESET:
    cpi temp, 1
    breq RX_DATA_TYPE
    rjmp RX_SERVICE_DONE
RX_DATA_TYPE:
    lds count, rx_pending_len
    tst count
    breq RX_SERVICE_DONE
    cpi count, 17
    brsh RX_SERVICE_DONE
    lds temp, rx_payload_width
    subi temp, 3
    cp temp, count
    brne RX_SERVICE_DONE
    lds temp, rx_seq_valid
    tst temp
    breq RX_SEQ_NEW
    lds temp, rx_last_seq
    lds r19, rx_pending_seq
    cp temp, r19
    breq RX_SEND_APP_ACK
RX_SEQ_NEW:
    ; Atomic capacity check: ring holds 31 bytes, never accept partial batch.
    ; available = (tail - head - 1) & 31.
    lds temp, rx_tail
    lds r19, rx_head
    sub temp, r19
    dec temp
    andi temp, 31
    cp temp, count
    brlo RX_SERVICE_DONE
    ldi ZL, low(rx_packet_buf)
    ldi ZH, high(rx_packet_buf)
RX_BATCH_ENQUEUE:
    ld char, Z+
    ; RX_ENQUEUE uses r19/r26/r27/temp, preserves Z and count.
    rcall RX_ENQUEUE
    dec count
    brne RX_BATCH_ENQUEUE
    lds temp, rx_pending_seq
    sts rx_last_seq, temp
    ldi temp, 1
    sts rx_seq_valid, temp
    rjmp RX_SEND_APP_ACK
RX_SESSION_RESET:
    ; Reset requires exactly [2,0,0], no payload.
    lds temp, rx_payload_width
    cpi temp, 3
    brne RX_SERVICE_DONE
    lds temp, rx_pending_len
    tst temp
    brne RX_SERVICE_DONE
    clr temp
    sts rx_seq_valid, temp
RX_SEND_APP_ACK:
    ldi char, 0x06
    rcall RADIO_SEND
RX_SERVICE_DONE:
    ret
RX_BAD_WIDTH:
    ; Invalid dynamic payload length: flush RX FIFO and clear RX_DR.
    ldi temp, 0xE2
    rcall COMMAND
    ldi regnum, 0x07
    ldi value, 0x40
    rcall WRITE_REG
    ret
RADIO_TX_SERVICE:
    rcall TX_DEQUEUE
    brcs TX_SERVICE_DONE
    rcall RADIO_SEND
TX_SERVICE_DONE:
    ret
RX_ENQUEUE:
    lds r26, rx_head
    mov r19, r26
    inc r19
    andi r19, 31
    lds temp, rx_tail
    cp r19, temp
    breq RX_FULL
    ldi r27, high(rx_ring)
    ldi temp, low(rx_ring)
    add r26, temp
    st X, char
    sts rx_head, r19
    clc
    ret
RX_FULL:
    lds r19, rx_overflow
    inc r19
    sts rx_overflow, r19
    sec
    ret
RX_DEQUEUE:
    lds r26, rx_tail
    lds r19, rx_head
    cp r26, r19
    breq RX_EMPTY
    ldi r27, high(rx_ring)
    ldi temp, low(rx_ring)
    add r26, temp
    ld char, X
    lds r19, rx_tail
    inc r19
    andi r19, 31
    sts rx_tail, r19
    clc
    ret
RX_EMPTY:
    sec
    ret
TX_ENQUEUE:
    lds r26, tx_head
    mov r19, r26
    inc r19
    andi r19, 31
    lds temp, tx_tail
    cp r19, temp
    breq TX_FULL
    ldi r27, high(tx_ring)
    ldi temp, low(tx_ring)
    add r26, temp
    st X, char
    sts tx_head, r19
    clc
    ret
TX_FULL:
    lds r19, tx_overflow
    inc r19
    sts tx_overflow, r19
    sec
    ret
TX_DEQUEUE:
    lds r26, tx_tail
    lds r19, tx_head
    cp r26, r19
    breq TX_EMPTY
    ldi r27, high(tx_ring)
    ldi temp, low(tx_ring)
    add r26, temp
    ld char, X
    lds r19, tx_tail
    inc r19
    andi r19, 31
    sts tx_tail, r19
    clc
    ret
TX_EMPTY:
    sec
    ret

; Enter PTX once. Keep CE low between packets.
RADIO_TX_BEGIN:
    rcall CE_LOW
    ldi regnum, 0x00
    ldi value, 0x0E
    rcall WRITE_REG
    ldi ticks, 2
    rcall DELAY_MS
    ret

; Send one payload while already in PTX. char=r23.
; Wait for TX_DS or MAX_RT before loading the next payload.
RADIO_TX_BYTE:
    rcall CSN_LOW
    ldi temp, 0xA0
    rcall SPI_BYTE
    mov temp, char
    rcall SPI_BYTE
    rcall CSN_HIGH
    rcall CE_HIGH
    rcall DELAY_20US
    rcall CE_LOW
BURST_WAIT_TX:
    rcall CSN_LOW
    ldi temp, 0xFF
    rcall SPI_BYTE
    mov flags, temp
    rcall CSN_HIGH
    sbrc flags, 5
    rjmp BURST_TX_DONE
    sbrc flags, 4
    rjmp BURST_TX_FAILED
    rjmp BURST_WAIT_TX
BURST_TX_DONE:
    ldi regnum, 0x07
    ldi value, 0x20
    rcall WRITE_REG
    ret
BURST_TX_FAILED:
    ldi regnum, 0x07
    ldi value, 0x10
    rcall WRITE_REG
    ldi temp, 0xE1
    rcall COMMAND
    ret

; Return to PRX once after entire message.
RADIO_TX_END:
    rcall CE_LOW
    ldi regnum, 0x00
    ldi value, 0x0F
    rcall WRITE_REG
    ldi ticks, 2
    rcall DELAY_MS
    rcall CE_HIGH
    ret

; Preserve the proven single-byte send for echo traffic.
RADIO_SEND:
    rcall RADIO_TX_BEGIN
    rcall RADIO_TX_BYTE
    ldi ticks, 1
    rcall DELAY_MS
    rcall RADIO_TX_END
    ret

; --------------------- Forth interpreter --------------------------
; PRINT_FLASH: Z points to zero-terminated Flash string. Sends one
; complete burst; Z is preserved by the radio SPI helpers.
PRINT_FLASH:
    rcall RADIO_TX_BEGIN
PF_NEXT:
    lpm char, Z+
    tst char
    breq PF_DONE
    rcall RADIO_TX_BYTE
    ldi ticks, 1
    rcall DELAY_MS
    rjmp PF_NEXT
PF_DONE:
    rcall RADIO_TX_END
    ret

; SEND_CHAR: one-byte radio output. Used for .S and diagnostics.
SEND_CHAR:
    rcall RADIO_SEND
    ret

; Print 16-bit unsigned r25:r24 as decimal, using subtraction of
; 10000,1000,100,10,1. Registers r24:r25 are modified.
PRINT_U16:
    ldi r26, low(DEC_POWERS*2)
    ldi r27, high(DEC_POWERS*2)
    ; X cannot LPM; copy Flash pointer into Z and preserve across sends
    movw r30, r26
    ldi r17, 5
    clr r15              ; leading nonzero seen
PU_DIGIT:
    lpm r20, Z+
    lpm r21, Z+
    clr r14
PU_SUB:
    cp r24, r20
    cpc r25, r21
    brlo PU_EMIT
    sub r24, r20
    sbc r25, r21
    inc r14
    rjmp PU_SUB
PU_EMIT:
    tst r14
    brne PU_PRINT
    tst r15
    brne PU_PRINT
    cpi r17, 1
    brne PU_SKIP
PU_PRINT:
    ldi r16, 1
    mov r15, r16
    mov char, r14
    subi char, -48
    push r20
    push r21
    push r24
    push r25
    rcall SEND_CHAR
    pop r25
    pop r24
    pop r21
    pop r20
PU_SKIP:
    dec r17
    brne PU_DIGIT
    ret

	;/////////////////////////////////

	
; ------------------------------------------------------------
; DUMP_COMPILE_STATE
;
; Prints:
; DBG TOKEN=... MODE=... HERE=... DEPTH=... TOP=...
;
; Uses existing PRINT_FLASH, PRINT_U16 and SEND_CHAR.
; Preserves all CPU registers and SREG.
; Does not change the Forth data stack.
; ------------------------------------------------------------

DUMP_COMPILE_STATE:
    push r0
    in   r0, 0x3F
    push r0
    push r1
    push r2
    push r3
    push r4
    push r5
    push r6
    push r7
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r18
    push r19
    push r20
    push r21
    push r22
    push r23
    push r24
    push r25
    push r26
    push r27
    push r28
    push r29
    push r30
    push r31

    ldi ZL, low(DBG_TOKEN*2)
    ldi ZH, high(DBG_TOKEN*2)
    rcall PRINT_FLASH

    clr r12
DBG_TOKEN_LOOP:
    lds r16, token_len
    cp r12, r16
    brsh DBG_TOKEN_DONE

    ldi XL, low(token)
    ldi XH, high(token)
    add XL, r12
    clr r17
    adc XH, r17
    ld char, X
    rcall SEND_CHAR

    inc r12
    rjmp DBG_TOKEN_LOOP

DBG_TOKEN_DONE:
    ldi ZL, low(DBG_MODE*2)
    ldi ZH, high(DBG_MODE*2)
    rcall PRINT_FLASH

    lds r24, compile_mode
    clr r25
    rcall PRINT_U16

    ldi ZL, low(DBG_HERE*2)
    ldi ZH, high(DBG_HERE*2)
    rcall PRINT_FLASH

    lds r24, ram_thread_here
    lds r25, ram_thread_here+1
    rcall PRINT_U16

    ldi ZL, low(DBG_DEPTH*2)
    ldi ZH, high(DBG_DEPTH*2)
    rcall PRINT_FLASH

    lds r24, stack_depth
    clr r25
    rcall PRINT_U16

    lds r16, stack_depth
    tst r16
    breq DBG_NO_TOP

    ldi ZL, low(DBG_TOP*2)
    ldi ZH, high(DBG_TOP*2)
    rcall PRINT_FLASH

    ; Y points to next free data-stack byte.
    movw r30, r28
    sbiw r30, 2
    ld r24, Z+
    ld r25, Z
    rcall PRINT_U16

DBG_NO_TOP:
    ldi char, 13
    rcall SEND_CHAR
    ldi char, 10
    rcall SEND_CHAR

    pop r31
    pop r30
    pop r29
    pop r28
    pop r27
    pop r26
    pop r25
    pop r24
    pop r23
    pop r22
    pop r21
    pop r20
    pop r19
    pop r18
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop r7
    pop r6
    pop r5
    pop r4
    pop r3
    pop r2
    pop r1
    pop r0
    out 0x3F, r0
    pop r0
    ret

DBG_TOKEN:
    .db "DBG TOKEN=", 0
DBG_MODE:
    .db " MODE=", 0
DBG_HERE:
    .db " HERE=", 0
DBG_DEPTH:
    .db " DEPTH=", 0
DBG_TOP:
    .db " TOP=", 0


	;/////////////////////////////////


; PRINT_SIGNED: signed 16-bit r25:r24
PRINT_SIGNED:
    sbrs r25, 7
    rjmp PRINT_U16
    com r24
    com r25
    adiw r24, 1
    push r24
    push r25
    ldi char, '-'
    rcall SEND_CHAR
    pop r25
    pop r24
    rjmp PRINT_U16

; PUSH_CELL r25:r24 -> data stack; carry set on failure.
PUSH_CELL:
    lds r16, stack_depth
    cpi r16, 128
    brsh PUSH_BAD
    st Y+, r24
    st Y+, r25
    inc r16
    sts stack_depth, r16
    clc
    ret
PUSH_BAD:
    sec
    ret
; POP_CELL -> r25:r24; carry set on underflow.
POP_CELL:
    lds r16, stack_depth
    tst r16
    breq POP_BAD
    sbiw r28, 2
    ld r24, Y+
    ld r25, Y+
    sbiw r28, 2
    dec r16
    sts stack_depth, r16
    clc
    ret
POP_BAD:
    sec
    ret

; Parser: space-delimited tokens, case-insensitive for A-Z.
; TOKEN_NEXT returns C=1 at end, C=0 with token NUL-terminated.
TOKEN_NEXT:
    lds r16, parse_pos
    ldi r26, low(tib)
    ldi r27, high(tib)
    add r26, r16
    clr r19
    adc r27, r19
TOKEN_SKIP:
    ld temp, X+
    tst temp
    breq TOKEN_END
    cpi temp, ' '
    breq TOKEN_SKIP
    cpi temp, 9
    breq TOKEN_SKIP
    ldi ZL, low(token)
    ldi ZH, high(token)
    clr r17
TOKEN_COPY:
    cpi temp, 'a'
    brlo TOKEN_STORE
    cpi temp, 'z'+1
    brsh TOKEN_STORE
    subi temp, 32
TOKEN_STORE:
    cpi r17, 15
    brsh TOKEN_ADVANCE
    st Z+, temp
    inc r17
TOKEN_ADVANCE:
    ld temp, X+
    tst temp
    breq TOKEN_FINISH
    cpi temp, ' '
    breq TOKEN_FINISH
    cpi temp, 9
    brne TOKEN_COPY
TOKEN_FINISH:
    tst temp
    brne TOKEN_TERMINATE
    sbiw r26, 1
TOKEN_TERMINATE:
    clr temp
    st Z, temp
    sts token_len, r17
    mov r16, r26
    subi r16, low(tib)
    sts parse_pos, r16
    clc
    ret
TOKEN_END:
    sec
    ret

/*
; Flash dictionary with linked headers. Each header stores a Flash
; WORD address link, followed by length/name. Code follows immediately.
; FIND_WORD returns the Flash word address of the first instruction.
; The assembler-time Link symbol points to the latest header.
FIND_WORD:
    ldi r24, low(Link)
    ldi r25, high(Link)

FIND_ENTRY:
    ; Convert Flash word address to byte address
    movw ZL, r24
    lsl ZL
    rol ZH

    ; Read link to previous definition
    lpm r14, Z+
    lpm r15, Z+

    ; Read dictionary name length
    lpm r16, Z+

    ; Compare with token length
    lds r19, token_len
    cp r16, r19
    brne FIND_NEXT

    ; Compare name characters
    ldi XL, low(token)
    ldi XH, high(token)

    mov r17, r16

FIND_COMPARE:
    ld r18, X+
    lpm r19, Z+

    cp r18, r19
    brne FIND_NEXT

    dec r17
    brne FIND_COMPARE

    ; Name matched.
    ; r16 still contains the dictionary name length.

    ; Even-length names have a padding byte
    sbrs r16, 0
    adiw ZL, 1

    ; Convert byte address to Flash word address
    lsr ZH
    ror ZL

    movw r24, ZL
    clc
    ret

FIND_NEXT:
    ; Follow previous dictionary link
    movw r24, r14

    mov r19, r24
    or r19, r25
    brne FIND_ENTRY

    ; Not found
    sec
    ret
*/

; Detect the two-character ." token (not a normal dictionary word).
IS_DOT_QUOTE:
    lds r18, token_len
    cpi r18, 2
    brne IDQ_NO
    lds r18, token
    cpi r18, '.'
    brne IDQ_NO
    lds r18, token+1
    cpi r18, '"'
    brne IDQ_NO
    clc
    ret
IDQ_NO:
    sec
    ret

IS_S_QUOTE:
    lds r18, token_len
    cpi r18, 2
    brne ISQ_NO
    lds r18, token
    cpi r18, 'S'
    brne ISQ_NO
    lds r18, token+1
    cpi r18, '"'
    brne ISQ_NO
    clc
    ret
ISQ_NO:
    sec
    ret

; Locate the closing quote in TIB. On success X points to the first
; character and r14 contains its length (maximum 120 bytes).
; parse_pos is advanced beyond the closing quote.
DQ_PARSE:
    lds r18, parse_pos
    ldi XL, low(tib)
    ldi XH, high(tib)
    add XL, r18
    clr r19
    adc XH, r19
    ; TOKEN_NEXT has already consumed the delimiter after .".
    movw r12, XL
    clr r14
DQ_SCAN:
    ld r18, X+
    tst r18
    breq DQ_PARSE_BAD
    cpi r18, '"'
    breq DQ_PARSE_OK
    mov r18, r14
    cpi r18, 120
    brsh DQ_PARSE_BAD
    inc r14
    rjmp DQ_SCAN
DQ_PARSE_OK:
    mov r18, XL
    subi r18, low(tib)
    sts parse_pos, r18
    movw XL, r12
    clc
    ret
DQ_PARSE_BAD:
    sec
    ret

; ." in interpretation state sends immediately; in compile state it
; appends XT_DOT_QUOTE, a 16-bit length, and packed character bytes.
; A failed compilation is rolled back by COMPILE_ABORT.
DOT_QUOTE_WORD:
    rcall DQ_PARSE
    brcs DQ_WORD_BAD
    lds r18, compile_mode
    tst r18
    brne DQ_COMPILE
    clr r15
    rcall SEND_RAM_BYTES
    clc
    ret
DQ_COMPILE:
    ldi r24, low(XT_DOT_QUOTE)
    ldi r25, high(XT_DOT_QUOTE)
    rcall RAM_COMPILE_XT
    brcs DQ_WORD_BAD
    mov r24, r14
    clr r25
    rcall RAM_COMPILE_XT
    brcs DQ_WORD_BAD
    ; Reconstruct start of string from updated parse_pos and its length.
    lds r18, parse_pos
    sub r18, r14
    dec r18         ; skip back over closing quote
    ldi XL, low(tib)
    ldi XH, high(tib)
    add XL, r18
    clr r19
    adc XH, r19
DQ_COMPILE_LOOP:
    tst r14
    breq DQ_WORD_OK
    ld r24, X+
    dec r14
    clr r25
    tst r14
    breq DQ_COMPILE_CELL
    ld r25, X+
    dec r14
DQ_COMPILE_CELL:
    push XL
    push XH
    rcall RAM_COMPILE_XT
    pop XH
    pop XL
    brcs DQ_WORD_BAD
    rjmp DQ_COMPILE_LOOP
DQ_WORD_OK:
    clc
    ret
DQ_WORD_BAD:
    sec
    ret

; S" ( -- c-addr u ) when interpreting, or compile inline counted text.
; Shares DQ_PARSE and the inline format with .".
S_QUOTE_WORD:
    call DQ_PARSE
    brcs SQ_WORD_BAD
    lds r18, compile_mode
    tst r18
    brne SQ_COMPILE
    ; X points into TIB, r14 is byte count.
    movw r24, XL
    call PUSH_CELL
    brcs SQ_WORD_BAD
    mov r24, r14
    clr r25
    call PUSH_CELL
    brcs SQ_WORD_BAD
    clc
    ret
SQ_COMPILE:
    ldi r24, low(XT_S_QUOTE)
    ldi r25, high(XT_S_QUOTE)
    call RAM_COMPILE_XT
    brcs SQ_WORD_BAD
    mov r24, r14
    clr r25
    call RAM_COMPILE_XT
    brcs SQ_WORD_BAD
    lds r18, parse_pos
    sub r18, r14
    dec r18
    ldi XL, low(tib)
    ldi XH, high(tib)
    add XL, r18
    clr r19
    adc XH, r19
SQ_COMPILE_LOOP:
    tst r14
    breq SQ_WORD_OK
    ld r24, X+
    dec r14
    clr r25
    tst r14
    breq SQ_COMPILE_CELL
    ld r25, X+
    dec r14
SQ_COMPILE_CELL:
    push XL
    push XH
    call RAM_COMPILE_XT
    pop XH
    pop XL
    brcs SQ_WORD_BAD
    rjmp SQ_COMPILE_LOOP
SQ_WORD_OK:
    clc
    ret
SQ_WORD_BAD:
    sec
    ret

; Send r15:r14 bytes from SRAM X, preserving pointer/count across radio.
SEND_RAM_BYTES:
    mov r18, r14
    or r18, r15
    breq SRB_DONE
SRB_NEXT:
    ld char, X+
    push XL
    push XH
    push r14
    push r15
    rcall SEND_CHAR
    pop r15
    pop r14
    pop XH
    pop XL
    movw r24, r14
    subi r24, 1
    sbci r25, 0
    movw r14, r24
    mov r18, r14
    or r18, r15
    brne SRB_NEXT
SRB_DONE:
    ret

; Decimal parser: unsigned 0..65535 or signed -32768..32767
; Returns C=0 and number in r25:r24, else C=1.
PARSE_NUMBER:
    ldi r26, low(token)
    ldi r27, high(token)
    clr r24
    clr r25
    clr r15
    ld temp, X+
    cpi temp, '-'
    brne PN_DIGIT
    ldi r16, 1
    mov r15, r16
    ld temp, X+
PN_DIGIT:
    tst temp
    breq PN_BAD
    cpi temp, '0'
    brlo PN_BAD
    cpi temp, '9'+1
    brsh PN_BAD
    subi temp, '0'
    mov r14, temp
    ; n*10 = n*2 + n*8; use 16-bit scratch r12:r13
    movw r12, r24
    lsl r24
    rol r25
    lsl r12
    rol r13
    lsl r12
    rol r13
    lsl r12
    rol r13
    add r24, r12
    adc r25, r13
    add r24, r14
    clr temp
    adc r25, temp
    ld temp, X+
    tst temp
    brne PN_DIGIT
    tst r15
    breq PN_OK
    com r24
    com r25
    adiw r24, 1
PN_OK:
    clc
    ret
PN_BAD:
    sec
    ret

; Interpret tokens, or compile them into the active RAM definition.
INTERPRET_LINE:
INTERPRET_NEXT:
    rcall TOKEN_NEXT
    brcc INTERPRET_HAVE_TOKEN
    rjmp INTERPRET_DONE
INTERPRET_HAVE_TOKEN:
    ; ." consumes the remainder of the quoted text, including spaces.
    rcall IS_DOT_QUOTE
    brcs INTERPRET_NOT_QUOTE
    rcall DOT_QUOTE_WORD
    brcc INTERPRET_NEXT
    lds r18, compile_mode
    tst r18
    brne DQ_COMPILE_FAILED
    jmp INTERPRET_UNKNOWN
DQ_COMPILE_FAILED:
    jmp COMPILE_ABORT
INTERPRET_NOT_QUOTE:
    call IS_S_QUOTE
    brcs INTERPRET_NOT_S_QUOTE
    call S_QUOTE_WORD
    brcc INTERPRET_SQ_SUCCESS
    lds r18, compile_mode
    tst r18
    brne INTERPRET_SQ_COMPILE_FAILED
    jmp INTERPRET_UNKNOWN
INTERPRET_SQ_COMPILE_FAILED:
    jmp COMPILE_ABORT
INTERPRET_SQ_SUCCESS:
    jmp INTERPRET_NEXT
INTERPRET_NOT_S_QUOTE:
    lds r18, compile_mode
    tst r18
    brne INTERPRET_COMPILING
    ; A colon consumes the following name itself.
    rcall IS_COLON
    brcs INTERPRET_LOOKUP
    rcall BEGIN_COLON
    rjmp INTERPRET_NEXT
INTERPRET_LOOKUP:
    rcall IS_CREATE
    brcs INTERPRET_CHECK_CONSTANT
    rcall CREATE_WORD
    rjmp INTERPRET_NEXT
INTERPRET_CHECK_CONSTANT:
    rcall IS_CONSTANT
    brcs INTERPRET_CHECK_VARIABLE
    rcall CONSTANT_WORD
    rjmp INTERPRET_NEXT
INTERPRET_CHECK_VARIABLE:
    rcall IS_VARIABLE
    brcs INTERPRET_NORMAL_LOOKUP
    rcall VARIABLE_WORD
    rjmp INTERPRET_NEXT
INTERPRET_NORMAL_LOOKUP:
    rcall FIND_WORD
    brcs INTERPRET_NUMBER
    rcall RUN_XT
    rjmp INTERPRET_NEXT
INTERPRET_NUMBER:
    rcall PARSE_NUMBER
    brcc INTERPRET_HAVE_NUMBER
    rjmp INTERPRET_UNKNOWN
INTERPRET_HAVE_NUMBER:
    rcall PUSH_CELL
    brcc INTERPRET_NEXT
    call WORD_OVERFLOW
    rjmp INTERPRET_NEXT
INTERPRET_COMPILING:
    rcall IS_IF
    brcs COMPILE_CHECK_ELSE
    rcall COMPILE_IF
    brcc CF_IF_OK
    jmp COMPILE_ABORT
CF_IF_OK:
    jmp INTERPRET_NEXT
COMPILE_CHECK_ELSE:
    rcall IS_ELSE
    brcs COMPILE_CHECK_THEN
    rcall COMPILE_ELSE
    brcc CF_ELSE_OK
    jmp COMPILE_ABORT
CF_ELSE_OK:
    jmp INTERPRET_NEXT
COMPILE_CHECK_THEN:
    rcall IS_THEN
    brcs COMPILE_CHECK_BEGIN
    rcall COMPILE_THEN
    brcc CF_THEN_OK
    jmp COMPILE_ABORT
CF_THEN_OK:
    jmp INTERPRET_NEXT
COMPILE_CHECK_BEGIN:
    rcall IS_BEGIN
    brcs COMPILE_CHECK_UNTIL
    rcall COMPILE_BEGIN
    brcc CF_BEGIN_OK
    jmp COMPILE_ABORT
CF_BEGIN_OK:
    jmp INTERPRET_NEXT
COMPILE_CHECK_UNTIL:
    rcall IS_UNTIL
    brcs COMPILE_CHECK_AGAIN
    rcall COMPILE_UNTIL
    brcc CF_UNTIL_OK
    jmp COMPILE_ABORT
CF_UNTIL_OK:
    jmp INTERPRET_NEXT
COMPILE_CHECK_AGAIN:
    rcall IS_AGAIN
    brcs COMPILE_CHECK_WHILE
    rcall COMPILE_AGAIN
    brcc CF_AGAIN_OK
    jmp COMPILE_ABORT
CF_AGAIN_OK:
    jmp INTERPRET_NEXT
COMPILE_CHECK_WHILE:
    rcall IS_WHILE
    brcs COMPILE_CHECK_REPEAT
    rcall COMPILE_WHILE
    brcc CF_WHILE_OK
    jmp COMPILE_ABORT
CF_WHILE_OK:
    jmp INTERPRET_NEXT
COMPILE_CHECK_REPEAT:
    rcall IS_REPEAT
    brcs COMPILE_CHECK_DO
    rcall COMPILE_REPEAT
    brcc CF_REPEAT_OK
    jmp COMPILE_ABORT
CF_REPEAT_OK:
    jmp INTERPRET_NEXT
COMPILE_CHECK_DO:
    rcall IS_DO
    brcs COMPILE_CHECK_QDO
    rcall COMPILE_DO
    brcc CF_DO_OK
    jmp COMPILE_ABORT
CF_DO_OK:
    jmp INTERPRET_NEXT
COMPILE_CHECK_QDO:
    rcall IS_QDO
    brcs COMPILE_CHECK_LOOP
    rcall COMPILE_QDO
    brcc CF_QDO_OK
    jmp COMPILE_ABORT
CF_QDO_OK:
    jmp INTERPRET_NEXT
COMPILE_CHECK_LOOP:
    rcall IS_LOOP
    brcs COMPILE_CHECK_PLUS_LOOP
    rcall COMPILE_LOOP
    brcc CF_LOOP_OK
    jmp COMPILE_ABORT
CF_LOOP_OK:
    jmp INTERPRET_NEXT
COMPILE_CHECK_PLUS_LOOP:
    rcall IS_PLUS_LOOP
    brcs COMPILE_CHECK_LEAVE
    rcall COMPILE_PLUS_LOOP
    brcc CF_PLUS_LOOP_OK
    jmp COMPILE_ABORT
CF_PLUS_LOOP_OK:
    jmp INTERPRET_NEXT
COMPILE_CHECK_LEAVE:
    rcall IS_LEAVE
    brcs COMPILE_REGULAR
    rcall COMPILE_LEAVE
    brcc CF_LEAVE_OK
    jmp COMPILE_ABORT
CF_LEAVE_OK:
    jmp INTERPRET_NEXT
COMPILE_REGULAR:
    rcall IS_SEMICOLON
    brcs COMPILE_WORD
    ldi r24, low(XT_EXIT)
    ldi r25, high(XT_EXIT)
    rcall RAM_COMPILE_XT
    brcs COMPILE_ABORT
    clr r18
    sts compile_mode, r18
    sts compile_loop_depth, r18
    rjmp INTERPRET_NEXT
COMPILE_WORD:
    rcall FIND_WORD
    brcs COMPILE_NUMBER
    rcall RAM_COMPILE_XT
    brcs COMPILE_ABORT
    rjmp INTERPRET_NEXT
COMPILE_NUMBER:
    rcall PARSE_NUMBER
    brcs COMPILE_ABORT
    ; Save literal value across compilation of XT_LIT.
    push r24
    push r25
    ldi r24, low(LIT_RUNTIME)
    ldi r25, high(LIT_RUNTIME)
    rcall RAM_COMPILE_XT
    brcs COMPILE_LIT_FAIL
    pop r25
    pop r24
    rcall RAM_COMPILE_XT
    brcs COMPILE_ABORT
    rjmp INTERPRET_NEXT
COMPILE_LIT_FAIL:
    pop r25
    pop r24
COMPILE_ABORT:
    ; Roll back unfinished unified dictionary definition.
    lds r18, compile_old_here
    sts ram_here, r18
    lds r18, compile_old_here+1
    sts ram_here+1, r18
    lds r18, compile_old_latest
    sts ram_latest, r18
    lds r18, compile_old_latest+1
    sts ram_latest+1, r18
    lds r18, compile_old_thread
    sts ram_thread_here, r18
    lds r18, compile_old_thread+1
    sts ram_thread_here+1, r18
    clr r18
    sts compile_mode, r18
    sts compile_loop_depth, r18
    ; Compilation failed: report once, discard remaining tokens on this line.
    ; Do not interpret unfinished definition tokens after rollback.
    ldi ZL, low(MSG_UNKNOWN*2)
    ldi ZH, high(MSG_UNKNOWN*2)
    rcall PRINT_FLASH
    jmp INTERPRET_DONE
INTERPRET_UNKNOWN:
    ; Preserve existing handling of unknown interpret-mode tokens.
    ldi ZL, low(MSG_UNKNOWN*2)
    ldi ZH, high(MSG_UNKNOWN*2)
    rcall PRINT_FLASH
    rjmp INTERPRET_NEXT
INTERPRET_DONE:
    ret

; C=0 only for the single-character token ':'
IS_COLON:
    lds r18, token_len
    cpi r18, 1
    brne NOT_COLON
    lds r18, token
    cpi r18, ':'
    brne NOT_COLON
    clc
    ret
NOT_COLON:
    sec
    ret
IS_SEMICOLON:
    lds r18, token_len
    cpi r18, 1
    brne NOT_SEMICOLON
    lds r18, token
    cpi r18, ';'
    brne NOT_SEMICOLON
    clc
    ret
NOT_SEMICOLON:
    sec
    ret

; Control-flow compilation uses the ordinary Forth DATA stack.
; Forward-branch placeholders are SRAM byte addresses. Runtime branch
; operands contain mirrored Flash BYTE addresses (SRAM address * 2).
; A balanced IF/ELSE/THEN must leave the compilation stack unchanged.
IS_IF:
    ldi ZL, low(IF_NAME*2)
    ldi ZH, high(IF_NAME*2)
    rjmp MATCH_CF_NAME
IS_ELSE:
    ldi ZL, low(ELSE_NAME*2)
    ldi ZH, high(ELSE_NAME*2)
    rjmp MATCH_CF_NAME
IS_THEN:
    ldi ZL, low(THEN_NAME*2)
    ldi ZH, high(THEN_NAME*2)
    rjmp MATCH_CF_NAME
IS_BEGIN:
    ldi ZL, low(BEGIN_NAME*2)
    ldi ZH, high(BEGIN_NAME*2)
    rjmp MATCH_CF_NAME
IS_UNTIL:
    ldi ZL, low(UNTIL_NAME*2)
    ldi ZH, high(UNTIL_NAME*2)
    rjmp MATCH_CF_NAME
IS_AGAIN:
    ldi ZL, low(AGAIN_NAME*2)
    ldi ZH, high(AGAIN_NAME*2)
    rjmp MATCH_CF_NAME
IS_WHILE:
    ldi ZL, low(WHILE_NAME*2)
    ldi ZH, high(WHILE_NAME*2)
    rjmp MATCH_CF_NAME
IS_REPEAT:
    ldi ZL, low(REPEAT_NAME*2)
    ldi ZH, high(REPEAT_NAME*2)
    rjmp MATCH_CF_NAME
IS_DO:
    ldi ZL, low(DO_NAME*2)
    ldi ZH, high(DO_NAME*2)
    rjmp MATCH_CF_NAME
IS_QDO:
    ldi ZL, low(QDO_NAME*2)
    ldi ZH, high(QDO_NAME*2)
    rjmp MATCH_CF_NAME
IS_LEAVE:
    ldi ZL, low(LEAVE_NAME*2)
    ldi ZH, high(LEAVE_NAME*2)
    rjmp MATCH_CF_NAME
IS_PLUS_LOOP:
    ldi ZL, low(PLUS_LOOP_NAME*2)
    ldi ZH, high(PLUS_LOOP_NAME*2)
    rjmp MATCH_CF_NAME
IS_LOOP:
    ldi ZL, low(LOOP_NAME*2)
    ldi ZH, high(LOOP_NAME*2)
    rjmp MATCH_CF_NAME
MATCH_CF_NAME:
    lpm r20, Z+
    lds r21, token_len
    cp r20, r21
    brne CF_NO_MATCH
    ldi XL, low(token)
    ldi XH, high(token)
CF_MATCH_LOOP:
    tst r20
    breq CF_MATCHED
    lpm r18, Z+
    ld r19, X+
    cp r18, r19
    brne CF_NO_MATCH
    dec r20
    rjmp CF_MATCH_LOOP
CF_MATCHED:
    clc
    ret
CF_NO_MATCH:
    sec
    ret
IF_NAME: .db 2, "IF", 0
ELSE_NAME: .db 4, "ELSE", 0
THEN_NAME: .db 4, "THEN", 0
BEGIN_NAME: .db 5, "BEGIN"
UNTIL_NAME: .db 5, "UNTIL"
AGAIN_NAME: .db 5, "AGAIN"
WHILE_NAME: .db 5, "WHILE"
REPEAT_NAME: .db 6, "REPEAT", 0
DO_NAME: .db 2, "DO", 0
QDO_NAME: .db 3, "?DO"
LOOP_NAME: .db 4, "LOOP", 0
PLUS_LOOP_NAME: .db 5, "+LOOP", 0
LEAVE_NAME: .db 5, "LEAVE"

; Append branch XT then a zero operand. Return placeholder address in r25:r24.
CF_EMIT_BRANCH:
    rcall RAM_COMPILE_XT
    brcs CF_EMIT_FAIL
    lds r22, ram_thread_here
    lds r23, ram_thread_here+1
    clr r24
    clr r25
    rcall RAM_COMPILE_XT
    brcs CF_EMIT_FAIL
    movw r24, r22
    clc
    ret
CF_EMIT_FAIL:
    sec
    ret

; r25:r24 is a branch placeholder in SRAM. Patch with the Flash
; BYTE address used by NEXT, including the 328 trampoline translation.
CF_PATCH:
    movw XL, r24
.if TARGET_MCU == 328
    ; Dictionary base/end are 0x0600/0x0800 for this target.
    cpi XH, high(RAM_DICT_BASE)
    brlo CF_PATCH_FAIL
    cpi XH, high(RAM_DICT_END)
    brsh CF_PATCH_FAIL
.else
    ; Preserve the hardware-tested Nano Every bounds check verbatim.
    cpi XH, 0x30
    brlo CF_PATCH_FAIL
    cpi XH, high(RAM_DICT_END)
    brsh CF_PATCH_FAIL
.endif
    lds r24, ram_thread_here
    lds r25, ram_thread_here+1
.if TARGET_MCU == 328
    ; SRAM byte address -> trampoline Flash WORD address.
    subi r24, low(-RAM_XT_OFFSET)
    sbci r25, high(-RAM_XT_OFFSET)
.endif
    lsl r24
    rol r25
    st X+, r24
    st X, r25
    clc
    ret
CF_PATCH_FAIL:
    sec
    ret

COMPILE_IF:
    ldi r24, low(XT_0BRANCH)
    ldi r25, high(XT_0BRANCH)
    rcall CF_EMIT_BRANCH
    brcs CF_IF_FAIL
    rcall PUSH_CELL
CF_IF_FAIL:
    ret

COMPILE_ELSE:
    ; Do not consume orig1 until the new branch has been emitted.
    lds r18, stack_depth
    tst r18
    breq CF_ELSE_FAIL
    ldi r24, low(XT_BRANCH)
    ldi r25, high(XT_BRANCH)
    rcall CF_EMIT_BRANCH
    brcs CF_ELSE_FAIL
    ; Temporarily save orig2 on hardware stack, not Forth return stack.
    push r24
    push r25
    rcall POP_CELL
    rcall CF_PATCH
    pop r25
    pop r24
    brcs CF_ELSE_FAIL
    rcall PUSH_CELL
    ret
CF_ELSE_FAIL:
    sec
    ret

COMPILE_THEN:
    rcall POP_CELL
    brcs CF_THEN_FAIL
    rcall CF_PATCH
CF_THEN_FAIL:
    ret

; BEGIN ( -- dest ): save SRAM dictionary byte address of next token.
COMPILE_BEGIN:
    lds r24, ram_thread_here
    lds r25, ram_thread_here+1
    rcall PUSH_CELL
    ret

; UNTIL ( dest -- ): append 0BRANCH and mirrored Flash BYTE target.
; If runtime flag is zero, branch back to BEGIN; otherwise continue.
COMPILE_UNTIL:
    lds r18, stack_depth
    tst r18
    brne CF_UNTIL_HAS_DEST
    jmp CF_LOOP_FAIL
CF_UNTIL_HAS_DEST:
    rcall POP_CELL
    ; Keep destination safe across dictionary writes.
    push r24
    push r25
    ldi r24, low(XT_0BRANCH)
    ldi r25, high(XT_0BRANCH)
    rcall RAM_COMPILE_XT
    brcs CF_UNTIL_DROP
    pop r25
    pop r24
    rjmp CF_COMPILE_DEST
CF_UNTIL_DROP:
    pop r25
    pop r24
    sec
    ret

; AGAIN ( dest -- ): append BRANCH and mirrored Flash BYTE target.
COMPILE_AGAIN:
    lds r18, stack_depth
    tst r18
    brne CF_AGAIN_HAS_DEST
    jmp CF_LOOP_FAIL
CF_AGAIN_HAS_DEST:
    rcall POP_CELL
    push r24
    push r25
    ldi r24, low(XT_BRANCH)
    ldi r25, high(XT_BRANCH)
    rcall RAM_COMPILE_XT
    brcs CF_AGAIN_DROP
    pop r25
    pop r24
    rjmp CF_COMPILE_DEST
CF_AGAIN_DROP:
    pop r25
    pop r24
    sec
    ret

; WHILE ( dest -- orig dest )
; Emit conditional forward branch and retain BEGIN destination on top.
; Uses the Forth data stack for both control-flow addresses.
COMPILE_WHILE:
    lds r18, stack_depth
    tst r18
    breq CF_WHILE_FAIL
    rcall POP_CELL
    push r24                 ; preserve BEGIN destination on hardware stack
    push r25
    ldi r24, low(XT_0BRANCH)
    ldi r25, high(XT_0BRANCH)
    rcall CF_EMIT_BRANCH     ; r25:r24 = forward operand placeholder
    brcs CF_WHILE_DROP
    rcall PUSH_CELL          ; orig
    brcs CF_WHILE_DROP
    pop r25
    pop r24
    rcall PUSH_CELL          ; dest (on top)
    ret
CF_WHILE_DROP:
    pop r25
    pop r24
CF_WHILE_FAIL:
    sec
    ret

; REPEAT ( orig dest -- )
; Append unconditional backward branch, then resolve WHILE's forward exit.
COMPILE_REPEAT:
    lds r18, stack_depth
    cpi r18, 2
    brlo CF_REPEAT_FAIL
    rcall POP_CELL           ; dest
    push r24
    push r25
    rcall POP_CELL           ; orig
    push r24
    push r25
    ldi r24, low(XT_BRANCH)
    ldi r25, high(XT_BRANCH)
    rcall RAM_COMPILE_XT
    brcs CF_REPEAT_DROP
    ; Compile mirrored Flash byte address of BEGIN.
    pop r25                  ; orig high (top saved control-flow cell)
    pop r24                  ; orig low
    pop r23                  ; dest high (BEGIN address)
    pop r22                  ; dest low
    push r24                 ; save orig again for forward patch
    push r25
    movw r24, r22
    rcall CF_COMPILE_DEST
    brcs CF_REPEAT_PATCH_DROP
    pop r25
    pop r24
    rcall CF_PATCH          ; forward exit targets instruction after BRANCH
    ret
CF_REPEAT_PATCH_DROP:
    pop r25
    pop r24
    sec
    ret
CF_REPEAT_DROP:
    pop r25
    pop r24
    pop r25
    pop r24
CF_REPEAT_FAIL:
    sec
    ret

 ; Counted-loop compile-time control frame on ordinary Forth data stack:
; ( orig-or-zero dest leave-head ). leave-head is a singly linked chain of
; branch operand addresses in RAM; zero terminates the chain.
; Each LEAVE compiles UNLOOP BRANCH, and stores the previous chain head
; in its own forward-branch operand until LOOP/+LOOP resolves all exits.
COMPILE_DO:
    clr r24
    clr r25
    rcall PUSH_CELL
    brcs CF_DO_FAIL
    ldi r24, low(XT_DO_RUNTIME)
    ldi r25, high(XT_DO_RUNTIME)
    rcall RAM_COMPILE_XT
    brcs CF_DO_FAIL
    rjmp CF_LOOP_BODY_START

COMPILE_QDO:
    ldi r24, low(XT_QDO_RUNTIME)
    ldi r25, high(XT_QDO_RUNTIME)
    rcall CF_EMIT_BRANCH
    brcs CF_DO_FAIL
    rcall PUSH_CELL
    brcs CF_DO_FAIL
CF_LOOP_BODY_START:
    lds r24, ram_thread_here
    lds r25, ram_thread_here+1
    rcall PUSH_CELL
    brcs CF_DO_FAIL
    clr r24
    clr r25
    rcall PUSH_CELL             ; initial empty LEAVE chain
    brcs CF_DO_FAIL
    ; Save the location of this loop's head cell. IF/THEN may add
    ; control-flow cells above it, so LEAVE must not POP the top cell.
    lds r18, compile_loop_depth
    cpi r18, 8
    brsh CF_DO_FAIL
    ldi XL, low(compile_loop_heads)
    ldi XH, high(compile_loop_heads)
    lsl r18
    add XL, r18
    clr r19
    adc XH, r19
    movw r24, YL
    sbiw r24, 2               ; PUSH_CELL advanced Y past head cell
    st X+, r24
    st X, r25
    lds r18, compile_loop_depth
    inc r18
    sts compile_loop_depth, r18
    clc
    ret
CF_DO_FAIL:
    sec
    ret

; LEAVE: append UNLOOP and an unconditional forward branch.
; The compile-time LEAVE chain is held in the loop's control frame.
COMPILE_LEAVE:
    lds r18, compile_loop_depth
    tst r18
    breq CF_LEAVE_NO_FRAME
    dec r18
    lsl r18
    ldi XL, low(compile_loop_heads)
    ldi XH, high(compile_loop_heads)
    add XL, r18
    clr r19
    adc XH, r19
    ld r22, X+                 ; address of current loop's head cell
    ld r23, X
    ; Save the head-cell address across the two compilation calls.
    push r22
    push r23
    movw XL, r22
    ld r22, X+                 ; previous LEAVE chain head
    ld r23, X
    push r22
    push r23
    ldi r24, low(XT_UNLOOP)
    ldi r25, high(XT_UNLOOP)
    rcall RAM_COMPILE_XT
    brcs CF_LEAVE_FAIL_NEW
    ldi r24, low(XT_BRANCH)
    ldi r25, high(XT_BRANCH)
    rcall CF_EMIT_BRANCH        ; new operand address
    brcs CF_LEAVE_FAIL_NEW
    pop r23                    ; old chain head high
    pop r22                    ; old chain head low
    movw XL, r24
    st X+, r22                 ; link to previous LEAVE
    st X, r23
    pop r23                    ; loop head cell address high
    pop r22                    ; low
    movw XL, r22
    st X+, r24                 ; replace chain head with new operand
    st X, r25
    clc
    ret
CF_LEAVE_FAIL_NEW:
    pop r23
    pop r22
    pop r23
    pop r22
CF_LEAVE_NO_FRAME:
    sec
    ret

; LOOP/+LOOP ( orig-or-zero dest leave-head -- )
COMPILE_LOOP:
    ldi r20, low(XT_LOOP_RUNTIME)
    ldi r21, high(XT_LOOP_RUNTIME)
    rjmp CF_COMPILE_COUNTED_LOOP
COMPILE_PLUS_LOOP:
    ldi r20, low(XT_PLUS_LOOP_RUNTIME)
    ldi r21, high(XT_PLUS_LOOP_RUNTIME)
CF_COMPILE_COUNTED_LOOP:
    push r20
    push r21
    lds r18, stack_depth
    cpi r18, 3
    brsh CF_LOOP_HAS_DEST
    pop r21
    pop r20
    sec
    ret
CF_LOOP_HAS_DEST:
    rcall POP_CELL              ; LEAVE chain head
    push r24
    push r25
    rcall POP_CELL              ; loop body destination
    push r24
    push r25
    pop r25                     ; body destination high
    pop r24                     ; body destination low
    pop r21                     ; leave head high
    pop r20                     ; leave head low
    ; Save both across the XT compiler, which can clobber r20..r23.
    push r20                    ; leave head low
    push r21                    ; leave head high
    push r24                    ; body destination low
    push r25                    ; body destination high
    ; The runtime XT is the pair saved at entry, below these four bytes.
    ; Recover runtime XT via hardware stack without disturbing saved cells.
    pop r25                    ; body destination high
    pop r24                    ; body destination low
    pop r21                    ; leave head high
    pop r20                    ; leave head low
    pop r23                    ; runtime XT high
    pop r22                    ; runtime XT low
    push r20
    push r21
    push r24
    push r25
    movw r24, r22
    rcall RAM_COMPILE_XT
    brcs CF_LOOP_COMPILE_FAIL
    pop r25                    ; body destination
    pop r24
    rcall CF_COMPILE_DEST
    brcs CF_LOOP_FAIL_POP
    rcall POP_CELL              ; ?DO placeholder (or zero)
    brcs CF_LOOP_FAIL_POP
    mov r18, r24
    or r18, r25
    breq CF_LOOP_PATCH_LEAVES
    rcall CF_PATCH
    brcs CF_LOOP_FAIL_POP
CF_LOOP_PATCH_LEAVES:
    pop r27                    ; chain head high
    pop r26                    ; chain head low
CF_LOOP_LEAVE_NEXT:
    mov r18, r26
    or r18, r27
    breq CF_LOOP_PATCH_DONE
    ; Save the original operand address BEFORE X+ increments XL.
    ; Otherwise CF_PATCH writes at operand+1 and corrupts the branch.
    movw r24, r26
    movw XL, r26
    ld r22, X+
    ld r23, X
    push r22
    push r23
    rcall CF_PATCH
    brcs CF_LOOP_LEAVE_FAIL
    pop r27
    pop r26
    rjmp CF_LOOP_LEAVE_NEXT
CF_LOOP_LEAVE_FAIL:
    pop r23
    pop r22
    sec
    ret
CF_LOOP_PATCH_DONE:
    lds r18, compile_loop_depth
    tst r18
    breq CF_LOOP_PATCH_DEPTH_FAIL
    dec r18
    sts compile_loop_depth, r18
    clc
    ret
CF_LOOP_PATCH_DEPTH_FAIL:
    sec
    ret
CF_LOOP_FAIL_POP:
    pop r25
    pop r24
    sec
    ret
CF_LOOP_COMPILE_FAIL:
    pop r25
    pop r24
    pop r21
    pop r20
    sec
    ret

; Convert SRAM destination to trampoline Flash BYTE address, then compile.
; This is used by BEGIN/UNTIL/AGAIN/REPEAT and counted LOOP back-edges.
CF_COMPILE_DEST:
.if TARGET_MCU == 328
    cpi r25, high(RAM_DICT_BASE)
    brlo CF_LOOP_FAIL
.else
    cpi r25, 0x30
    brlo CF_LOOP_FAIL
.endif
    cpi r25, high(RAM_DICT_END)
    brsh CF_LOOP_FAIL
.if TARGET_MCU == 328
    subi r24, low(-RAM_XT_OFFSET)
    sbci r25, high(-RAM_XT_OFFSET)
.endif
    lsl r24
    rol r25
    rcall RAM_COMPILE_XT
    ret
CF_LOOP_FAIL:
    sec
    ret

 ; Inline operands use mirrored RAM byte IP 0x6000..0x6FFF (+4 per cell),
; or actual Flash byte IP (+2 per cell). Flash branch targets are
; absolute Flash BYTE addresses, matching NEXT's representation.
INLINE_SKIP_CELL:
    movw r24, r2
    mov r18, r3
    andi r18, 0xF0
    cpi r18, 0x60
    brne ISC_FLASH
    adiw r24, 4
    rjmp ISC_DONE
ISC_FLASH:
    adiw r24, 2
ISC_DONE:
    movw r2, r24
    ret

BRANCH_RUNTIME:
    mov r18, r3
    andi r18, 0xF0
    cpi r18, 0x60
    brne BRANCH_FROM_FLASH
    ; Original SRAM branch operand, byte address stored in SRAM.
    movw r24, r2
    lsr r25
    ror r24
.if TARGET_MCU == 328
    subi r24, low(RAM_XT_OFFSET)
    sbci r25, high(RAM_XT_OFFSET)
.endif
    movw XL, r24
    ld r18, X+
    ld r19, X
    movw r2, r18
    jmp NEXT
BRANCH_FROM_FLASH:
    movw ZL, r2
    lpm r18, Z+
    lpm r19, Z+
    movw r2, r18
    jmp NEXT

 ; Counted-loop parameters live on the existing Forth return stack.
; At DO, the caller IP has already been pushed by DOCOL.
; Layout (low to high addresses): ... saved IP, index, limit <- forth_rp.
; LOOP removes both cells on completion. Early EXIT from inside a loop
; requires UNLOOP, as in standard Forth.
; DO does not skip an initially empty range; ?DO does.
; ?DO consumes ( limit start -- ). If equal, branch past LOOP
; without creating a return-stack frame. Otherwise skip the inline
; forward operand and enter the same runtime as DO.
QDO_RUNTIME:
    lds r18, stack_depth
    cpi r18, 2
    brsh QDO_HAVE_ARGS
    jmp WORD_UNDERFLOW_NEXT
QDO_HAVE_ARGS:
    call POP_CELL
    movw r12, r24             ; start
    call POP_CELL
    movw r14, r24             ; limit
    cp r12, r14
    cpc r13, r15
    brne QDO_ENTER
    jmp BRANCH_RUNTIME       ; inline forward target
QDO_ENTER:
    call INLINE_SKIP_CELL
    movw r26, FRP_L
    cpi r27, high(return_stack)
    brne DO_RSTACK_FULL
    cpi r26, 0xFC
    brsh DO_RSTACK_FULL
    rjmp DO_PUSH_FRAME

DO_RUNTIME:
    lds r18, stack_depth
    cpi r18, 2
    brsh DO_HAVE_ARGS
    jmp WORD_UNDERFLOW_NEXT
DO_HAVE_ARGS:
    ; Four bytes must fit in the 256-byte software return stack.
    movw r26, FRP_L
    cpi r27, high(return_stack)
    brne DO_RSTACK_FULL
    cpi r26, 0xFC
    brsh DO_RSTACK_FULL
    ; Start is topmost data cell, followed by limit.
    call POP_CELL
    movw r12, r24
    call POP_CELL
    movw r14, r24
DO_PUSH_FRAME:
    movw r26, FRP_L
    st X+, r12
    st X+, r13
    st X+, r14
    st X+, r15
    movw FRP_L, r26
    jmp NEXT
DO_RSTACK_FULL:
    jmp WORD_OVERFLOW_NEXT

; +LOOP ( n -- ) advances the innermost index by a signed cell.
; Crossing is detected by the sign change of (index - limit), in
; 16-bit modular arithmetic. This handles positive and negative steps,
; including increments that do not land exactly on the limit.
PLUS_LOOP_RUNTIME:
    lds r18, stack_depth
    tst r18
    brne PLUS_LOOP_HAS_STEP
    jmp WORD_UNDERFLOW_NEXT
PLUS_LOOP_HAS_STEP:
    movw XL, FRP_L
    cpi XH, high(return_stack)
    brne PLUS_LOOP_FRAME_PRESENT
    cpi XL, 4
    brsh PLUS_LOOP_FRAME_PRESENT
    jmp WORD_UNDERFLOW_NEXT
PLUS_LOOP_FRAME_PRESENT:
    call POP_CELL
    movw r22, r24             ; signed increment
    movw XL, FRP_L
    sbiw XL, 4
    ld r24, X+               ; old index
    ld r25, X+
    ld r20, X+               ; limit
    ld r21, X
    movw r18, r24
    sub r18, r20
    sbc r19, r21             ; old index - limit
    add r24, r22
    adc r25, r23             ; new index
    mov r17, r24
    sub r17, r20
    mov r16, r25
    sbc r16, r21             ; new high byte of (index-limit)
    eor r16, r19             ; bit 7 changes when limit crossed
    sbrc r16, 7
    jmp LOOP_FINISHED
    ; Save new index at beginning of current frame.
    sbiw XL, 3
    st X+, r24
    st X, r25
    jmp BRANCH_RUNTIME

LOOP_RUNTIME:
    ; Top return-stack frame: index (2 bytes), limit (2 bytes).
    movw r26, FRP_L
    ; Must have room for the frame; malformed LOOP is an error.
    cpi r27, high(return_stack)
    brne LOOP_FRAME_PRESENT
    cpi r26, 4
    brsh LOOP_FRAME_PRESENT
    jmp WORD_UNDERFLOW_NEXT
LOOP_FRAME_PRESENT:
    sbiw r26, 4
    ld r24, X+
    ld r25, X+
    adiw r24, 1
    ld r20, X+
    ld r21, X
    cp r24, r20
    cpc r25, r21
    breq LOOP_FINISHED
    ; Write updated index back to the frame's first cell.
    sbiw r26, 3
    st X+, r24
    st X, r25
    jmp BRANCH_RUNTIME
LOOP_FINISHED:
    ; Drop index and limit, preserving the caller's saved IP.
    movw r26, FRP_L
    sbiw r26, 4
    movw FRP_L, r26
    call INLINE_SKIP_CELL
    jmp NEXT

ZBRANCH_RUNTIME:
    call POP_CELL
    brcs ZBRANCH_UNDERFLOW
    mov r18, r24
    or r18, r25
    brne ZBRANCH_NOT_ZERO
    jmp BRANCH_RUNTIME
ZBRANCH_NOT_ZERO:
    call INLINE_SKIP_CELL
    jmp NEXT
ZBRANCH_UNDERFLOW:
    jmp WORD_UNDERFLOW_NEXT

; CREATE is a parsing word: consume the next name from the input line.
IS_CREATE:
    lds r18, token_len
    cpi r18, 6
    brne IC_NO
    ldi ZL, low(token)
    ldi ZH, high(token)
    ldi r18, 'C'
    ld r19, Z+
    cp r18, r19
    brne IC_NO
    ldi r18, 'R'
    ld r19, Z+
    cp r18, r19
    brne IC_NO
    ldi r18, 'E'
    ld r19, Z+
    cp r18, r19
    brne IC_NO
    ldi r18, 'A'
    ld r19, Z+
    cp r18, r19
    brne IC_NO
    ldi r18, 'T'
    ld r19, Z+
    cp r18, r19
    brne IC_NO
    ldi r18, 'E'
    ld r19, Z+
    cp r18, r19
    brne IC_NO
    clc
    ret
IC_NO:
    sec
    ret

; CONSTANT ( x "name" -- ): create a RAM entry that pushes x.
IS_CONSTANT:
    lds r18, token_len
    cpi r18, 8
    brne ICON_NO
    ldi ZL, low(token)
    ldi ZH, high(token)
    ld r19, Z+
    cpi r19, 'C'
    brne ICON_NO
    ld r19, Z+
    cpi r19, 'O'
    brne ICON_NO
    ld r19, Z+
    cpi r19, 'N'
    brne ICON_NO
    ld r19, Z+
    cpi r19, 'S'
    brne ICON_NO
    ld r19, Z+
    cpi r19, 'T'
    brne ICON_NO
    ld r19, Z+
    cpi r19, 'A'
    brne ICON_NO
    ld r19, Z+
    cpi r19, 'N'
    brne ICON_NO
    ld r19, Z+
    cpi r19, 'T'
    brne ICON_NO
    clc
    ret
ICON_NO:
    sec
    ret

CONSTANT_WORD:
    ; Require a value before consuming the name or changing dictionary.
    lds r18, stack_depth
    tst r18
    breq CONST_BAD
    rcall TOKEN_NEXT
    brcs CONST_BAD
    lds r18, token_len
    tst r18
    breq CONST_BAD
    ; Align header as CREATE does.
    lds XL, ram_here
    lds XH, ram_here+1
    sbrs XL, 0
    rjmp CONST_ALIGNED
    cpi XH, high(RAM_DICT_END)
    brsh CONST_BAD
    clr r18
    st X+, r18
    sts ram_here, XL
    sts ram_here+1, XH
    sts ram_thread_here, XL
    sts ram_thread_here+1, XH
CONST_ALIGNED:
    ; RAM_CREATE leaves at least four bytes for marker and value.
    rcall RAM_CREATE
    brcs CONST_BAD
    rcall POP_CELL
    ; POP_CELL succeeds: stack depth was checked above.
    lds XL, ram_here
    lds XH, ram_here+1
    ldi r18, 0xFD
    st X+, r18
    ldi r18, 0xFF
    st X+, r18
    st X+, r24
    st X+, r25
    sts ram_here, XL
    sts ram_here+1, XH
    sts ram_thread_here, XL
    sts ram_thread_here+1, XH
    ret
CONST_BAD:
    ldi ZL, low(MSG_UNKNOWN*2)
    ldi ZH, high(MSG_UNKNOWN*2)
    rcall PRINT_FLASH
    ret

; VARIABLE ( "name" -- ): create a named, zero-initialised 16-bit cell.
; Reuses the CREATE entry marker 0xFFFE, so execution returns the
; address of the cell, and @ / ! access its contents.
IS_VARIABLE:
    lds r18, token_len
    cpi r18, 8
    brne IVAR_NO
    ldi ZL, low(token)
    ldi ZH, high(token)
    ld r19, Z+
    cpi r19, 'V'
    brne IVAR_NO
    ld r19, Z+
    cpi r19, 'A'
    brne IVAR_NO
    ld r19, Z+
    cpi r19, 'R'
    brne IVAR_NO
    ld r19, Z+
    cpi r19, 'I'
    brne IVAR_NO
    ld r19, Z+
    cpi r19, 'A'
    brne IVAR_NO
    ld r19, Z+
    cpi r19, 'B'
    brne IVAR_NO
    ld r19, Z+
    cpi r19, 'L'
    brne IVAR_NO
    ld r19, Z+
    cpi r19, 'E'
    brne IVAR_NO
    clc
    ret
IVAR_NO:
    sec
    ret

VARIABLE_WORD:
    rcall TOKEN_NEXT
    brcs VAR_BAD
    lds r18, token_len
    tst r18
    breq VAR_BAD
    ; Align the dictionary entry, matching CREATE/CONSTANT.
    lds XL, ram_here
    lds XH, ram_here+1
    sbrs XL, 0
    rjmp VAR_ALIGNED
    cpi XH, high(RAM_DICT_END)
    brsh VAR_BAD
    clr r18
    st X+, r18
    sts ram_here, XL
    sts ram_here+1, XH
    sts ram_thread_here, XL
    sts ram_thread_here+1, XH
VAR_ALIGNED:
    ; RAM_CREATE reserves space for the 2-byte marker and 2-byte cell.
    rcall RAM_CREATE
    brcs VAR_BAD
    lds XL, ram_here
    lds XH, ram_here+1
    ldi r18, 0xFE
    st X+, r18
    ldi r18, 0xFF
    st X+, r18
    clr r18
    st X+, r18
    st X+, r18
    sts ram_here, XL
    sts ram_here+1, XH
    sts ram_thread_here, XL
    sts ram_thread_here+1, XH
    ret
VAR_BAD:
    ldi ZL, low(MSG_UNKNOWN*2)
    ldi ZH, high(MSG_UNKNOWN*2)
    rcall PRINT_FLASH
    ret

; CREATE name --  (execution of name leaves its data-field address).
; The marker 0xFFFE distinguishes created words from colon definitions.
CREATE_WORD:
    rcall TOKEN_NEXT
    brcs CW_BAD
    lds r18, token_len
    tst r18
    breq CW_BAD
    ; Ensure a word-aligned header after any odd ALLOT.
    lds XL, ram_here
    lds XH, ram_here+1
    sbrs XL, 0
    rjmp CW_ALIGNED
    cpi XH, high(RAM_DICT_END)
    brsh CW_BAD
    clr r18
    st X+, r18
    sts ram_here, XL
    sts ram_here+1, XH
    sts ram_thread_here, XL
    sts ram_thread_here+1, XH
CW_ALIGNED:
    rcall RAM_CREATE
    brcs CW_BAD
    lds XL, ram_here
    lds XH, ram_here+1
    ; RAM_CREATE reserves 4 bytes for marker and minimum body.
    ldi r18, 0xFE
    st X+, r18
    ldi r18, 0xFF
    st X+, r18
    sts ram_here, XL
    sts ram_here+1, XH
    sts ram_thread_here, XL
    sts ram_thread_here+1, XH
    ret
CW_BAD:
    ldi ZL, low(MSG_UNKNOWN*2)
    ldi ZH, high(MSG_UNKNOWN*2)
    rcall PRINT_FLASH
    ret

BEGIN_COLON:
    ; TOKEN_NEXT reads the definition name (except startup bootstrap).
    lds r18, compile_mode
    cpi r18, 2
    breq BEGIN_NAME_READY
    rcall TOKEN_NEXT
    brcc BEGIN_NAME_READY
    jmp BEGIN_FAIL
BEGIN_NAME_READY:
    lds r18, token_len
    tst r18
    brne BEGIN_NAME_NONEMPTY
    jmp BEGIN_FAIL
BEGIN_NAME_NONEMPTY:
    ; Save allocation pointer and previous latest for rollback (both pointers mirror).
    lds r18, ram_here
    sts compile_old_here, r18
    lds r18, ram_here+1
    sts compile_old_here+1, r18
    lds r18, ram_latest
    sts compile_old_latest, r18
    lds r18, ram_latest+1
    sts compile_old_latest+1, r18
    lds r18, ram_thread_here
    sts compile_old_thread, r18
    lds r18, ram_thread_here+1
    sts compile_old_thread+1, r18
    ; Align the next header if ALLOT left HERE odd.
    lds XL, ram_here
    lds XH, ram_here+1
    sbrs XL, 0
    rjmp BC_ALIGNED
    cpi XH, high(RAM_DICT_END)
    brsh BEGIN_FAIL
    clr r18
    st X+, r18
    sts ram_here, XL
    sts ram_here+1, XH
    sts ram_thread_here, XL
    sts ram_thread_here+1, XH
BC_ALIGNED:
    ; Create the header at the current unified dictionary pointer.
    ; RAM_CREATE ensures room for the header, entry marker and EXIT.
    ; Its XT is the byte address immediately following the header.
    rcall RAM_CREATE
    brcs BEGIN_FAIL
    lds XL, ram_thread_here
    lds XH, ram_thread_here+1
    ldi r18, 0xFF
    st X+, r18
    st X+, r18
    sts ram_thread_here, XL
    sts ram_thread_here+1, XH
    sts ram_here, XL
    sts ram_here+1, XH
    clr r18
    sts compile_loop_depth, r18
    ldi r18, 1
    sts compile_mode, r18
    ret
BEGIN_FAIL:
    ldi ZL, low(MSG_UNKNOWN*2)
    ldi ZH, high(MSG_UNKNOWN*2)
    rcall PRINT_FLASH
    ret

READ_REG:
    rcall CSN_LOW
    mov temp, regnum
    rcall SPI_BYTE
    ldi temp, 0xFF
    rcall SPI_BYTE
    rcall CSN_HIGH
    ret
WRITE_REG:
    rcall CSN_LOW
    mov temp, regnum
    ori temp, 0x20
    rcall SPI_BYTE
    mov temp, value
    rcall SPI_BYTE
    rcall CSN_HIGH
    ret
WRITE_ADDRESS:
    rcall CSN_LOW
    mov temp, regnum
    ori temp, 0x20
    rcall SPI_BYTE
    ldi count, 5
ADDRESS_LOOP:
    lpm temp, Z+
    rcall SPI_BYTE
    dec count
    brne ADDRESS_LOOP
    rcall CSN_HIGH
    ret
COMMAND:
    rcall CSN_LOW
    rcall SPI_BYTE
    rcall CSN_HIGH
    ret
; MCU-dependent nRF24 hardware interface.
; Shared packet protocol and nRF24 register configuration are above.
RADIO_HW_INIT:
.if TARGET_MCU == 4809
    ldi temp, CE_MASK
    sts PORTA_OUTCLR, temp
    sts PORTA_DIRSET, temp
    ldi temp, CSN_MASK
    sts PORTE_OUTSET, temp
    ldi temp, SPI_OUT
    sts PORTE_DIRSET, temp
    ldi temp, MISO_MASK
    sts PORTE_DIRCLR, temp
    ldi temp, 0x02
    sts PORTMUX_TWISPIROUTEA, temp
    ldi temp, 0x04
    sts SPI0_CTRLB, temp
    ldi temp, 0x21
    sts SPI0_CTRLA, temp
.else
    ; ATmega328P Nano: CE=D7/PD7, CSN=D8/PB0,
    ; MOSI=D11/PB3, MISO=D12/PB4, SCK=D13/PB5.
    cbi PORTD, 7
    sbi DDRD, 7
    sbi PORTB, 0
    sbi DDRB, 0
    ; Hardware SS (PB2/D10) MUST remain an output to prevent
    ; accidental loss of SPI master mode if the pin is driven low.
    sbi PORTB, 2
    sbi DDRB, 2
    sbi DDRB, 3
    sbi DDRB, 5
    cbi DDRB, 4
    ; SPI master, enabled, F_CPU/16; mode 0, MSB first.
    ldi temp, (1<<SPE)|(1<<MSTR)|(1<<SPR0)
    out SPCR, temp
    clr temp
    out SPSR, temp
.endif
    ret
CE_LOW:
.if TARGET_MCU == 4809
    ldi r19, CE_MASK
    sts PORTA_OUTCLR, r19
.else
    cbi PORTD, 7
.endif
    ret
CE_HIGH:
.if TARGET_MCU == 4809
    ldi r19, CE_MASK
    sts PORTA_OUTSET, r19
.else
    sbi PORTD, 7
.endif
    ret
CSN_LOW:
.if TARGET_MCU == 4809
    ldi r19, CSN_MASK
    sts PORTE_OUTCLR, r19
.else
    cbi PORTB, 0
.endif
    ret
CSN_HIGH:
.if TARGET_MCU == 4809
    ldi r19, CSN_MASK
    sts PORTE_OUTSET, r19
.else
    sbi PORTB, 0
.endif
    ret
SPI_BYTE:
.if TARGET_MCU == 4809
    sts SPI0_DATA, temp
SPI_WAIT:
    lds r19, SPI0_INTFLAGS
    sbrs r19, 7
    rjmp SPI_WAIT
    lds temp, SPI0_DATA
.else
    out SPDR, temp
SPI_WAIT:
    in r19, SPSR
    sbrs r19, SPIF
    rjmp SPI_WAIT
    in temp, SPDR
.endif
    ret
DELAY_20US:
    ldi r19, 140
DELAY_20US_LOOP:
    dec r19
    brne DELAY_20US_LOOP
    ret
DELAY_MS:
    ldi r24, low(5000)
    ldi r25, high(5000)
DELAY_MS_LOOP:
    sbiw r24, 1
    brne DELAY_MS_LOOP
    dec ticks
    brne DELAY_MS
    ret
ADDRESS_TX:
    .db "2Node", 0
ADDRESS_RX:
    .db "1Node", 0
MESSAGE:
    .db "Forth RF ready",13,10,0,0
MSG_OK:
    .db " ok",13,10,0,0
MSG_UNKNOWN:
    .db " ? ",0,0
MSG_UNDER:
    .db " stack underflow",13,10,0,0
MSG_OVER:
    .db " stack overflow",13,10,0,0
MSG_STACK:
    .db 13,10,0,0


; 16-bit decimal place values, little-endian
DEC_POWERS:
    .dw 10000,1000,100,10,1

