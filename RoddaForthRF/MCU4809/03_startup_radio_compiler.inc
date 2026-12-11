.org 0x0100
RESET:
    ; Keep interrupt vectors at the start of Flash.
    ; Required when BOOTEND is non-zero.
    lds r16, CPUINT_CTRLA
    ori r16, 0x40
    ldi r17, 0xD8
    out CPU_CCP, r17
    sts CPUINT_CTRLA, r16

    clr ZERO
    ldi temp, high(RAMEND)
    out CPU_SPH, temp
    ldi temp, low(RAMEND)
    out CPU_SPL, temp
    clr temp
    clr INLINE_OFFSET
    sts autostart_active, temp
    sts radio_ready, temp
    sts tx_output_len, temp
    sts tx_echo_len, temp
    sts rf_tx_ok, temp
    sts rf_tx_ok+1, temp
    sts rf_tx_fail, temp
    sts rf_tx_fail+1, temp
    sts rf_tx_seq, temp
    sts rf_tx_attempts, temp
    sts rf_tx_drop, temp
    sts rf_tx_drop+1, temp
    sts rx_head, temp
    sts rx_tail, temp
    sts rx_overflow, temp
    sts rx_seq_valid, temp
    sts rx_last_seq, temp
    sts rx_pending_seq, temp
    sts rx_pending_type, temp
    sts rx_pending_len, temp
    sts rx_payload_width, temp
    sts tib_len, temp
    sts parse_pos, temp
    sts servo_ready, temp
    sts servo_us, temp
    sts servo_us+1, temp
    sts oled_ready, temp
    sts oled_error, temp
    sts oled_address, temp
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
    ; RTC is dedicated to MS; independent of CPU prescaler and servo TCA0.
    clr temp
    sts RTC_CTRLA, temp
RTC_MS_WAIT_STOP:
    lds temp, RTC_STATUS
    tst temp
    brne RTC_MS_WAIT_STOP
    clr temp
    sts RTC_CLKSEL, temp       ; internal 32.768 kHz oscillator
    ldi temp, 0xFF
    sts RTC_PER, temp
    sts RTC_PER+1, temp
RTC_MS_WAIT_PER:
    lds temp, RTC_STATUS
    tst temp
    brne RTC_MS_WAIT_PER
    ldi temp, 0x29            ; DIV32, RTCEN
    sts RTC_CTRLA, temp
RTC_MS_WAIT_START:
    lds temp, RTC_STATUS
    tst temp
    brne RTC_MS_WAIT_START
    jmp INIT_RAM_DICTIONARY
RESET_DICTIONARY_READY:
    call INIT_FLASH_DICTIONARY
    ; SPI/TWI routing is also needed by standalone peripheral applications.
    ldi temp, 0x02
    sts PORTMUX_TWISPIROUTEA, temp
    jmp AUTOSTART_CHECK
RESET_RF_START:
    call RADIO_INIT_ONCE
    call RADIO_OUTPUT_FLUSH
    jmp MAIN

; Callable hardware driver; leaves Forth IP and both Forth stacks intact.
RADIO_INIT_ONCE:
    lds temp, radio_ready
    tst temp
    breq RADIO_INIT_HARDWARE
    ret
RADIO_INIT_HARDWARE:
    ldi temp, CE_MASK
    sts PORTA_OUTCLR, temp
    sts PORTA_DIRSET, temp
    ldi temp, CSN_MASK
    sts PORTE_OUTSET, temp
    ldi temp, SPI_OUT
    sts PORTE_DIRSET, temp
    ldi temp, MISO_MASK
    sts PORTE_DIRCLR, temp
    ldi temp, 0x04
    sts SPI0_CTRLB, temp
    ldi temp, 0x21
    sts SPI0_CTRLA, temp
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

    ; Send greeting through the buffered output path.
    ldi ZH, high(MESSAGE*2)
    ldi ZL, low(MESSAGE*2)
    ldi temp, 1
    sts radio_ready, temp
    ldi r24, low(RADIO_INIT_RETURN)
    ldi r25, high(RADIO_INIT_RETURN)
    movw r0, r24
    jmp RADIO_FLASH_CONT
RADIO_INIT_RETURN:
    ret

MAIN:
    rcall RADIO_RX_SERVICE
    rcall RX_DEQUEUE
    brcc MAIN_HAVE_CHAR
    call RADIO_ECHO_FLUSH
    rjmp MAIN
MAIN_HAVE_CHAR:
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
    ; Store input before echo; no hardware stack needed.
    ldi r26, low(tib)
    ldi r27, high(tib)
    add r26, temp
    clr r19
    adc r27, r19
    st X, char
    inc temp
    sts tib_len, temp
    rjmp KEY_ECHO_MAIN
KEY_BACKSPACE:
    lds temp, tib_len
    tst temp
    breq MAIN
    dec temp
    sts tib_len, temp
    ; PC terminal performs visual erase for a single echoed backspace.
    ldi char, 8
KEY_ECHO_MAIN:
    ldi ZL, low(MAIN)
    ldi ZH, high(MAIN)
    jmp RADIO_ECHO_CONT
KEY_LINE_READY:
    ldi char, 13
    ldi ZL, low(KEY_ECHO_LF)
    ldi ZH, high(KEY_ECHO_LF)
    jmp RADIO_ECHO_CONT
KEY_ECHO_LF:
    ldi char, 10
    ldi ZL, low(KEY_LINE_TERMINATE)
    ldi ZH, high(KEY_LINE_TERMINATE)
    jmp RADIO_ECHO_CONT
KEY_LINE_TERMINATE:
    lds temp, tib_len
    ldi r26, low(tib)
    ldi r27, high(tib)
    add r26, temp
    clr r19
    adc r27, r19
    st X, r19
    clr temp
    sts parse_pos, temp
    jmp INTERPRET_LINE
KEY_INTERPRET_RESUME:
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
    ldi ZL, low(MAIN)
    ldi ZH, high(MAIN)
    jmp RADIO_CHAR_CONT
KEY_PRINT_OK:
    ldi ZL, low(MSG_OK*2)
    ldi ZH, high(MSG_OK*2)
KEY_PRINT_STATUS:
    ldi r24, low(MAIN)
    ldi r25, high(MAIN)
    movw r0, r24
    jmp RADIO_FLASH_CONT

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

RADIO_MS_POLL:
    lds temp, radio_ready
    tst temp
    breq RADIO_MS_SKIP
    call RADIO_RX_SERVICE
RADIO_MS_SKIP:
    jmp GPIO_MS_RESUME

RADIO_RX_SERVICE:
    ; Dynamic payload: obtain actual width before reading R_RX_PAYLOAD.
    ldi regnum, 0x17
    call READ_REG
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
    call CSN_LOW
    ldi temp, 0x61             ; R_RX_PAYLOAD
    call SPI_BYTE
    ldi temp, 0xFF
    call SPI_BYTE
    sts rx_pending_type, temp
    ldi temp, 0xFF
    call SPI_BYTE
    sts rx_pending_len, temp
    ldi temp, 0xFF
    call SPI_BYTE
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
    call SPI_BYTE
    st Z+, temp
    dec count
    rjmp RX_PAYLOAD_READ
RX_PAYLOAD_DONE:
    call CSN_HIGH
    ldi regnum, 0x07
    ldi value, 0x40
    call WRITE_REG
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
    breq RX_SERVICE_DONE_JMP
    cpi count, 17
    brsh RX_SERVICE_DONE_JMP
    lds temp, rx_payload_width
    subi temp, 3
    cp temp, count
    breq RX_DATA_VALID
RX_SERVICE_DONE_JMP:
    rjmp RX_SERVICE_DONE
RX_DATA_VALID:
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
    brlo RX_SERVICE_DONE_JMP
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
    lds temp, rx_pending_seq
    tst temp
    brne RX_SERVICE_DONE
    clr temp
    sts rx_seq_valid, temp
RX_SEND_APP_ACK:
    ldi ticks, 1
    call DELAY_MS
    rcall RADIO_TX_BEGIN
    rcall RADIO_TX_ACK
    ldi ticks, 1
    call DELAY_MS
    rcall RADIO_TX_END
RX_SERVICE_DONE:
    ret
RX_BAD_WIDTH:
    ; Invalid dynamic payload length: flush RX FIFO and clear RX_DR.
    ldi temp, 0xE2
    call COMMAND
    ldi regnum, 0x07
    ldi value, 0x40
    call WRITE_REG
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
; Enter PTX once. Keep CE low between packets.
RADIO_TX_BEGIN:
   call CE_LOW
    ldi regnum, 0x00
    ldi value, 0x0E
    call WRITE_REG
    ldi ticks, 2
    call DELAY_MS
    ret

 ; Stage 1: typed single-character packets, sequence zero for text.
; ACK packets have length zero and echo the received sequence.
RADIO_TX_BYTE:
    ldi flags, RF_OUTPUT
    rjmp RADIO_TX_TEXT
RADIO_TX_ECHO:
    ldi flags, RF_ECHO
RADIO_TX_TEXT:
    call CSN_LOW
    ldi temp, 0xA0
    call SPI_BYTE
    mov temp, flags
    call SPI_BYTE
    ldi temp, 1
    call SPI_BYTE
    clr temp
    call SPI_BYTE
    mov temp, char
    call SPI_BYTE
    rjmp RADIO_TX_LAUNCH
RADIO_TX_ACK:
    call CSN_LOW
    ldi temp, 0xA0
    call SPI_BYTE
    ldi temp, RF_APP_ACK
    call SPI_BYTE
    clr temp
    call SPI_BYTE
    lds temp, rx_pending_seq
    call SPI_BYTE
RADIO_TX_LAUNCH:
    call CSN_HIGH
    call CE_HIGH
    call DELAY_20US
    call CE_LOW
BURST_WAIT_TX:
    call CSN_LOW
    ldi temp, 0xFF
    call SPI_BYTE
    mov flags, temp
    call CSN_HIGH
    sbrc flags, 5
    rjmp BURST_TX_DONE
    sbrc flags, 4
    rjmp BURST_TX_FAILED
    rjmp BURST_WAIT_TX
BURST_TX_DONE:
    lds temp, rf_tx_ok
    inc temp
    sts rf_tx_ok, temp
    brne BURST_TX_DONE_COUNTED
    lds temp, rf_tx_ok+1
    inc temp
    sts rf_tx_ok+1, temp
BURST_TX_DONE_COUNTED:
    ldi regnum, 0x07
    ldi value, 0x20
    call WRITE_REG
    clc
    ret
BURST_TX_FAILED:
    lds temp, rf_tx_fail
    inc temp
    sts rf_tx_fail, temp
    brne BURST_TX_FAILED_COUNTED
    lds temp, rf_tx_fail+1
    inc temp
    sts rf_tx_fail+1, temp
BURST_TX_FAILED_COUNTED:
    ldi regnum, 0x07
    ldi value, 0x10
    call WRITE_REG
    ldi temp, 0xE1
    call COMMAND
    sec
    ret

; Return to PRX once after entire message.
RADIO_TX_END:
    call CE_LOW
    ldi regnum, 0x00
    ldi value, 0x0F
    call WRITE_REG
    ldi ticks, 2
    call DELAY_MS
    call CE_HIGH
    ret

; Append ordinary output. Preserve X, Z, r0-r15, r17 and char.
; Flush on full buffer, LF or the silent compiler line-complete marker.
RADIO_OUTPUT_APPEND:
    push XL
    push XH
    lds temp, tx_output_len
    ldi XL, low(tx_output_buf)
    ldi XH, high(tx_output_buf)
    add XL, temp
    adc XH, ZERO
    st X, char
    inc temp
    sts tx_output_len, temp
    pop XH
    pop XL
    cpi temp, RF_OUTPUT_MAX
    breq RADIO_OUTPUT_FLUSH
    cpi char, 10
    breq RADIO_OUTPUT_FLUSH
    cpi char, 0x1E
    breq RADIO_OUTPUT_FLUSH
    ret

; Send [RF_OUTPUT, length, sequence, bytes...] in one PTX session.
; Same clobber contract as the original RADIO_SEND.
RADIO_OUTPUT_FLUSH:
    lds temp, tx_output_len
    tst temp
    brne RADIO_OUTPUT_NONEMPTY
    ret
RADIO_OUTPUT_NONEMPTY:
    push XL
    push XH
    call RADIO_TX_BEGIN
    ldi temp, 3
    sts rf_tx_attempts, temp
RADIO_OUTPUT_RETRY:
    call CSN_LOW
    ldi temp, 0xA0
    call SPI_BYTE
    ldi temp, RF_OUTPUT
    call SPI_BYTE
    lds flags, tx_output_len
    mov temp, flags
    call SPI_BYTE
    lds temp, rf_tx_seq
    call SPI_BYTE
    ldi XL, low(tx_output_buf)
    ldi XH, high(tx_output_buf)
RADIO_OUTPUT_LOAD:
    ld temp, X+
    call SPI_BYTE
    dec flags
    brne RADIO_OUTPUT_LOAD
    call RADIO_TX_LAUNCH
    brcc RADIO_OUTPUT_FINISH
    call RADIO_RETRY_FAILED
    brcc RADIO_OUTPUT_RETRY
RADIO_OUTPUT_FINISH:
    call RADIO_ADVANCE_SEQ
    ldi ticks, 1
    call DELAY_MS
    call RADIO_TX_END
    sts tx_output_len, ZERO
    pop XH
    pop XL
RADIO_OUTPUT_EMPTY:
    ret

; Jump-based output entry. Z holds continuation word address.
RADIO_CHAR_CONT:
    lds temp, radio_ready
    tst temp
    breq RADIO_CHAR_SKIP
    call RADIO_OUTPUT_APPEND
RADIO_CHAR_SKIP:
    ijmp

 ; Keyboard echoes are buffered separately from ordinary Forth output.
; Preserve continuation Z and the existing radio register contract.
RADIO_ECHO_CONT:
    lds temp, radio_ready
    tst temp
    breq RADIO_ECHO_SKIP
    call RADIO_OUTPUT_FLUSH
    call RADIO_ECHO_APPEND
RADIO_ECHO_SKIP:
    ijmp

RADIO_ECHO_APPEND:
    push XL
    push XH
    lds temp, tx_echo_len
    ldi XL, low(tx_echo_buf)
    ldi XH, high(tx_echo_buf)
    add XL, temp
    adc XH, ZERO
    st X, char
    inc temp
    sts tx_echo_len, temp
    pop XH
    pop XL
    cpi temp, RF_ECHO_MAX
    breq RADIO_ECHO_FLUSH
    ; CR and LF must be visible before interpretation starts.
    cpi char, 13
    breq RADIO_ECHO_FLUSH
    cpi char, 10
    breq RADIO_ECHO_FLUSH
    ; A single manual key normally empties the ring immediately.
    lds temp, rx_head
    lds r19, rx_tail
    cp temp, r19
    breq RADIO_ECHO_FLUSH
    ret

; Send [RF_ECHO, length, sequence, bytes...] using the existing TX timing.
; MAIN also flushes on an empty dequeue (e.g. ignored trailing input).
RADIO_ECHO_FLUSH:
    lds temp, tx_echo_len
    tst temp
    brne RADIO_ECHO_NONEMPTY
    ret
RADIO_ECHO_NONEMPTY:
    push XL
    push XH
    call RADIO_TX_BEGIN
    ldi temp, 3
    sts rf_tx_attempts, temp
RADIO_ECHO_RETRY:
    call CSN_LOW
    ldi temp, 0xA0
    call SPI_BYTE
    ldi temp, RF_ECHO
    call SPI_BYTE
    lds flags, tx_echo_len
    mov temp, flags
    call SPI_BYTE
    lds temp, rf_tx_seq
    call SPI_BYTE
    ldi XL, low(tx_echo_buf)
    ldi XH, high(tx_echo_buf)
RADIO_ECHO_LOAD:
    ld temp, X+
    call SPI_BYTE
    dec flags
    brne RADIO_ECHO_LOAD
    call RADIO_TX_LAUNCH
    brcc RADIO_ECHO_FINISH
    call RADIO_RETRY_FAILED
    brcc RADIO_ECHO_RETRY
RADIO_ECHO_FINISH:
    call RADIO_ADVANCE_SEQ
    ldi ticks, 1
    call DELAY_MS
    call RADIO_TX_END
    sts tx_echo_len, ZERO
    pop XH
    pop XL
RADIO_ECHO_EMPTY:
    ret

 ; Failed hardware attempt: retain software buffer and sequence.
; Carry clear = retry, carry set = exhausted (count dropped packet).
RADIO_RETRY_FAILED:
    lds temp, rf_tx_attempts
    dec temp
    sts rf_tx_attempts, temp
    breq RADIO_RETRY_EXHAUSTED
    ldi ticks, 2
    call DELAY_MS
    clc
    ret
RADIO_RETRY_EXHAUSTED:
    lds temp, rf_tx_drop
    inc temp
    sts rf_tx_drop, temp
    brne RADIO_RETRY_DROP_DONE
    lds temp, rf_tx_drop+1
    inc temp
    sts rf_tx_drop+1, temp
RADIO_RETRY_DROP_DONE:
    sec
    ret
RADIO_ADVANCE_SEQ:
    lds temp, rf_tx_seq
    inc temp
    sts rf_tx_seq, temp
    ret

 ; Error-message radio entry: Z = Flash byte pointer, r25:r24 =
; continuation word address. Driver owns all hardware calls here.
; r9:r8 is scratch on error paths and preserved by the radio helpers.
RADIO_ERROR_BURST:
    lds temp, radio_ready
    tst temp
    brne RADIO_ERROR_RF
AUTOSTART_ERROR:
    ; Breakpoint here: Z points to error text; preserve continuation.
    movw ZL, r24
    ijmp
RADIO_ERROR_RF:
    movw r8, r24
RADIO_ERROR_BYTE:
    lpm char, Z+
    tst char
    breq RADIO_ERROR_DONE
    call RADIO_OUTPUT_APPEND
    rjmp RADIO_ERROR_BYTE
RADIO_ERROR_DONE:
    call RADIO_OUTPUT_FLUSH
    movw ZL, r8
    ijmp

; Flash text burst, Z = byte pointer, r1:r0 = continuation.
; Driver preserves export header and thread state in r8-r15.
RADIO_FLASH_CONT:
    lds temp, radio_ready
    tst temp
    brne RADIO_FLASH_RF
    movw ZL, r0
    ijmp
RADIO_FLASH_RF:
RADIO_FLASH_BYTE:
    lpm char, Z+
    tst char
    breq RADIO_FLASH_DONE
    call RADIO_OUTPUT_APPEND
    rjmp RADIO_FLASH_BYTE
RADIO_FLASH_DONE:
    call RADIO_OUTPUT_FLUSH
    movw ZL, r0
    ijmp

; --------------------- Forth interpreter --------------------------
; Parser: space-delimited tokens, case-insensitive for A-Z.
; TOKEN_NEXT_CONT returns C=1 at end, C=0 with token NUL-terminated.
TOKEN_NEXT_CONT:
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
    movw ZL, r22
    ijmp
TOKEN_END:
    sec
    movw ZL, r22
    ijmp

 ; Shared quote parser: r22:r23 continuation, X=start, r14=length.
DQ_PARSE:
    lds r18, parse_pos
    ldi XL, low(tib)
    ldi XH, high(tib)
    add XL, r18
    adc XH, ZERO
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
    rjmp DQ_PARSE_RETURN
DQ_PARSE_BAD:
    sec
DQ_PARSE_RETURN:
    movw ZL, r22
    ijmp

DOT_QUOTE_WORD:
    ldi r22, low(DQ_PARSED)
    ldi r23, high(DQ_PARSED)
    rjmp DQ_PARSE
DQ_PARSED:
    brcc DQ_VALID
    rjmp QUOTE_BAD
DQ_VALID:
    lds r18, compile_mode
    tst r18
    brne DQ_COMPILE
DQ_SEND_NEXT:
    tst r14
    brne DQ_SEND_BYTE
    jmp INTERPRET_NEXT
DQ_SEND_BYTE:
    ld char, X+
    dec r14
    ldi ZL, low(DQ_SEND_NEXT)
    ldi ZH, high(DQ_SEND_NEXT)
    jmp RADIO_CHAR_CONT
DQ_COMPILE:
    ldi r24, low(XT_DOT_QUOTE)
    ldi r25, high(XT_DOT_QUOTE)
    rjmp QUOTE_COMPILE

S_QUOTE_WORD:
    ldi r22, low(SQ_PARSED)
    ldi r23, high(SQ_PARSED)
    rjmp DQ_PARSE
SQ_PARSED:
    brcc SQ_VALID
    rjmp QUOTE_BAD
SQ_VALID:
    lds r18, compile_mode
    tst r18
    brne SQ_COMPILE
    ; Reserve both stack cells before writing either.
    movw r24, YL
    adiw r24, 4
    ldi r18, low(data_stack+256)
    ldi r19, high(data_stack+256)
    cp r18, r24
    cpc r19, r25
    brlo QUOTE_BAD
    st Y+, XL
    st Y+, XH
    st Y+, r14
    st Y+, ZERO
    jmp INTERPRET_NEXT
SQ_COMPILE:
    ldi r24, low(XT_S_QUOTE)
    ldi r25, high(XT_S_QUOTE)
QUOTE_COMPILE:
    ; Reserve XT + length + even-padded text in one operation.
    lds ZL, ram_thread_here
    lds ZH, ram_thread_here+1
    movw r20, ZL
    mov r18, r14
    inc r18
    andi r18, 0xFE
    subi r18, -4
    add r20, r18
    adc r21, ZERO
    ldi r18, low(RAM_DICT_END)
    ldi r19, high(RAM_DICT_END)
    cp r18, r20
    cpc r19, r21
    brlo QUOTE_FULL
    st Z+, r24
    st Z+, r25
    st Z+, r14
    st Z+, ZERO
    mov r18, r14
QUOTE_COPY:
    tst r18
    breq QUOTE_PAD
    ld r19, X+
    st Z+, r19
    dec r18
    rjmp QUOTE_COPY
QUOTE_PAD:
    sbrc r14, 0
    st Z+, ZERO
    sts ram_thread_here, ZL
    sts ram_thread_here+1, ZH
    sts ram_here, ZL
    sts ram_here+1, ZH
    jmp INTERPRET_NEXT
QUOTE_FULL:
    ldi r18, 1
    sts compile_dict_full, r18
QUOTE_BAD:
    lds r18, compile_mode
    tst r18
    breq QUOTE_INTERPRET_BAD
    jmp COMPILE_ABORT
QUOTE_INTERPRET_BAD:
    jmp INTERPRET_UNKNOWN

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

    ; n*10 = n*2 + n*8
    ; Reject unsigned overflow during multiplication.
    movw r12, r24
    lsl r24
    rol r25
    brcs PN_BAD
    lsl r12
    rol r13
    brcs PN_BAD
    lsl r12
    rol r13
    brcs PN_BAD
    lsl r12
    rol r13
    brcs PN_BAD
    add r24, r12
    adc r25, r13
    brcs PN_BAD

    ; Add digit and reject unsigned overflow.
    add r24, r14
    clr temp
    adc r25, temp
    brcs PN_BAD

    ld temp, X+
    tst temp
    brne PN_DIGIT
    tst r15
    breq PN_OK

    ; Negative magnitude must be <= 32768 (0x8000).
    cpi r25, 0x80
    brlo PN_NEGATE
    brne PN_BAD
    tst r24
    brne PN_BAD
PN_NEGATE:
    com r24
    com r25
    adiw r24, 1
PN_OK:
    clc
    movw ZL, r22
    ijmp
PN_BAD:
    sec
    movw ZL, r22
    ijmp

; Interpret tokens, or compile them into the active RAM definition.
INTERPRET_LINE:
INTERPRET_NEXT:
    ldi r22, low(INTERPRET_TOKEN_DONE)
    ldi r23, high(INTERPRET_TOKEN_DONE)
    jmp TOKEN_NEXT_CONT
INTERPRET_TOKEN_DONE:
    brcc INTERPRET_HAVE_TOKEN
    rjmp INTERPRET_DONE
INTERPRET_HAVE_TOKEN:
    sts compile_dict_full, ZERO
    lds r18, compile_discard
    tst r18
    breq INTERPRET_ACTIVE_TOKEN
    jmp DISCARD_TOKEN
INTERPRET_ACTIVE_TOKEN:
    ; ." consumes the remainder of the quoted text, including spaces.
    lds r18, token_len
    cpi r18, 2
    brne INTERPRET_NOT_QUOTE
    lds r18, token
    cpi r18, '.'
    brne INTERPRET_NOT_QUOTE
    lds r18, token+1
    cpi r18, '"'
    brne INTERPRET_NOT_QUOTE
    jmp DOT_QUOTE_WORD
INTERPRET_NOT_QUOTE:
    lds r18, token_len
    cpi r18, 2
    brne INTERPRET_NOT_S_QUOTE
    lds r18, token
    cpi r18, 'S'
    brne INTERPRET_NOT_S_QUOTE
    lds r18, token+1
    cpi r18, '"'
    brne INTERPRET_NOT_S_QUOTE
    jmp S_QUOTE_WORD
INTERPRET_NOT_S_QUOTE:
    lds r18, compile_mode
    tst r18
	breq INTERPRET_COMPILING_SKIP
	jmp INTERPRET_COMPILING
INTERPRET_COMPILING_SKIP:
    ; A colon consumes the following name itself.
    lds r18, token_len
    cpi r18, 1
    brne INTERPRET_LOOKUP
    lds r18, token
    cpi r18, ':'
    brne INTERPRET_LOOKUP
    jmp BEGIN_COLON
INTERPRET_LOOKUP:
    lds r18, token_len
    cpi r18, 6
    brne INTERPRET_CHECK_CONSTANT
    ldi ZL, low(token)
    ldi ZH, high(token)
    ldi r18, 'C'
    ld r19, Z+
    cp r18, r19
    brne INTERPRET_CHECK_CONSTANT
    ldi r18, 'R'
    ld r19, Z+
    cp r18, r19
    brne INTERPRET_CHECK_CONSTANT
    ldi r18, 'E'
    ld r19, Z+
    cp r18, r19
    brne INTERPRET_CHECK_CONSTANT
    ldi r18, 'A'
    ld r19, Z+
    cp r18, r19
    brne INTERPRET_CHECK_CONSTANT
    ldi r18, 'T'
    ld r19, Z+
    cp r18, r19
    brne INTERPRET_CHECK_CONSTANT
    ldi r18, 'E'
    ld r19, Z+
    cp r18, r19
    brne INTERPRET_CHECK_CONSTANT
    jmp CREATE_WORD
INTERPRET_CHECK_CONSTANT:
    lds r18, token_len
    cpi r18, 8
    brne INTERPRET_CHECK_VARIABLE
    ldi ZL, low(token)
    ldi ZH, high(token)
    ld r19, Z+
    cpi r19, 'C'
    brne INTERPRET_CHECK_VARIABLE
    ld r19, Z+
    cpi r19, 'O'
    brne INTERPRET_CHECK_VARIABLE
    ld r19, Z+
    cpi r19, 'N'
    brne INTERPRET_CHECK_VARIABLE
    ld r19, Z+
    cpi r19, 'S'
    brne INTERPRET_CHECK_VARIABLE
    ld r19, Z+
    cpi r19, 'T'
    brne INTERPRET_CHECK_VARIABLE
    ld r19, Z+
    cpi r19, 'A'
    brne INTERPRET_CHECK_VARIABLE
    ld r19, Z+
    cpi r19, 'N'
    brne INTERPRET_CHECK_VARIABLE
    ld r19, Z+
    cpi r19, 'T'
    brne INTERPRET_CHECK_VARIABLE
    jmp CONSTANT_WORD
INTERPRET_CHECK_VARIABLE:
    lds r18, token_len
    cpi r18, 8
    brne INTERPRET_NORMAL_LOOKUP
    ldi ZL, low(token)
    ldi ZH, high(token)
    ld r19, Z+
    cpi r19, 'V'
    brne INTERPRET_NORMAL_LOOKUP
    ld r19, Z+
    cpi r19, 'A'
    brne INTERPRET_NORMAL_LOOKUP
    ld r19, Z+
    cpi r19, 'R'
    brne INTERPRET_NORMAL_LOOKUP
    ld r19, Z+
    cpi r19, 'I'
    brne INTERPRET_NORMAL_LOOKUP
    ld r19, Z+
    cpi r19, 'A'
    brne INTERPRET_NORMAL_LOOKUP
    ld r19, Z+
    cpi r19, 'B'
    brne INTERPRET_NORMAL_LOOKUP
    ld r19, Z+
    cpi r19, 'L'
    brne INTERPRET_NORMAL_LOOKUP
    ld r19, Z+
    cpi r19, 'E'
    brne INTERPRET_NORMAL_LOOKUP
    jmp VARIABLE_WORD
INTERPRET_NORMAL_LOOKUP:
    ldi r20, low(INTERPRET_LOOKUP_DONE)
    ldi r21, high(INTERPRET_LOOKUP_DONE)
    jmp FIND_WORD
INTERPRET_LOOKUP_DONE:
    brcs INTERPRET_NUMBER
    jmp RUN_XT
INTERPRET_NUMBER:
    ldi r22, low(INTERPRET_NUMBER_DONE)
    ldi r23, high(INTERPRET_NUMBER_DONE)
    jmp PARSE_NUMBER
INTERPRET_NUMBER_DONE:
    brcc INTERPRET_HAVE_NUMBER
    rjmp INTERPRET_UNKNOWN
INTERPRET_HAVE_NUMBER:
    cpi YH, high(data_stack+256)
    brsh CS_SAFE_2
    st Y+, r24
    st Y+, r25
    jmp INTERPRET_NEXT
CS_SAFE_2:
    ldi ZL, low(MSG_OVER*2)
    ldi ZH, high(MSG_OVER*2)
    ldi r24, low(INTERPRET_NEXT)
    ldi r25, high(INTERPRET_NEXT)
    jmp RADIO_ERROR_BURST
INTERPRET_COMPILING:
    ldi r30, low(IF_NAME*2)
    ldi r31, high(IF_NAME*2)
    ldi r22, low(CF3_MATCH_IF)
    ldi r23, high(CF3_MATCH_IF)
    jmp MATCH_CF_NAME
CF3_MATCH_IF:
    brcs COMPILE_CHECK_ELSE
    jmp COMPILE_IF
COMPILE_CHECK_ELSE:
    ldi r30, low(ELSE_NAME*2)
    ldi r31, high(ELSE_NAME*2)
    ldi r22, low(CF3_MATCH_ELSE)
    ldi r23, high(CF3_MATCH_ELSE)
    jmp MATCH_CF_NAME
CF3_MATCH_ELSE:
    brcs COMPILE_CHECK_THEN
    jmp COMPILE_ELSE
COMPILE_CHECK_THEN:
    ldi r30, low(THEN_NAME*2)
    ldi r31, high(THEN_NAME*2)
    ldi r22, low(CF3_MATCH_THEN)
    ldi r23, high(CF3_MATCH_THEN)
    jmp MATCH_CF_NAME
CF3_MATCH_THEN:
    brcs COMPILE_CHECK_BEGIN
    jmp COMPILE_THEN
COMPILE_CHECK_BEGIN:
    ldi r30, low(BEGIN_NAME*2)
    ldi r31, high(BEGIN_NAME*2)
    ldi r22, low(CF3_MATCH_BEGIN)
    ldi r23, high(CF3_MATCH_BEGIN)
    jmp MATCH_CF_NAME
CF3_MATCH_BEGIN:
    brcs COMPILE_CHECK_UNTIL
    jmp COMPILE_BEGIN
COMPILE_CHECK_UNTIL:
    ldi r30, low(UNTIL_NAME*2)
    ldi r31, high(UNTIL_NAME*2)
    ldi r22, low(CF3_MATCH_UNTIL)
    ldi r23, high(CF3_MATCH_UNTIL)
    jmp MATCH_CF_NAME
CF3_MATCH_UNTIL:
    brcs COMPILE_CHECK_AGAIN
    jmp COMPILE_UNTIL
COMPILE_CHECK_AGAIN:
    ldi r30, low(AGAIN_NAME*2)
    ldi r31, high(AGAIN_NAME*2)
    ldi r22, low(CF3_MATCH_AGAIN)
    ldi r23, high(CF3_MATCH_AGAIN)
    jmp MATCH_CF_NAME
CF3_MATCH_AGAIN:
    brcs COMPILE_CHECK_WHILE
    jmp COMPILE_AGAIN
COMPILE_CHECK_WHILE:
    ldi r30, low(WHILE_NAME*2)
    ldi r31, high(WHILE_NAME*2)
    ldi r22, low(CF3_MATCH_WHILE)
    ldi r23, high(CF3_MATCH_WHILE)
    jmp MATCH_CF_NAME
CF3_MATCH_WHILE:
    brcs COMPILE_CHECK_REPEAT
    jmp COMPILE_WHILE
COMPILE_CHECK_REPEAT:
    ldi r30, low(REPEAT_NAME*2)
    ldi r31, high(REPEAT_NAME*2)
    ldi r22, low(CF3_MATCH_REPEAT)
    ldi r23, high(CF3_MATCH_REPEAT)
    jmp MATCH_CF_NAME
CF3_MATCH_REPEAT:
    brcs COMPILE_CHECK_DO
    jmp COMPILE_REPEAT
COMPILE_CHECK_DO:
    ldi r30, low(DO_NAME*2)
    ldi r31, high(DO_NAME*2)
    ldi r22, low(CF3_MATCH_DO)
    ldi r23, high(CF3_MATCH_DO)
    jmp MATCH_CF_NAME
CF3_MATCH_DO:
    brcs COMPILE_CHECK_QDO
    jmp COMPILE_DO
COMPILE_CHECK_QDO:
    ldi r30, low(QDO_NAME*2)
    ldi r31, high(QDO_NAME*2)
    ldi r22, low(CF3_MATCH_QDO)
    ldi r23, high(CF3_MATCH_QDO)
    jmp MATCH_CF_NAME
CF3_MATCH_QDO:
    brcs COMPILE_CHECK_LOOP
    jmp COMPILE_QDO
COMPILE_CHECK_LOOP:
    ldi r30, low(LOOP_NAME*2)
    ldi r31, high(LOOP_NAME*2)
    ldi r22, low(CF3_MATCH_LOOP)
    ldi r23, high(CF3_MATCH_LOOP)
    jmp MATCH_CF_NAME
CF3_MATCH_LOOP:
    brcs COMPILE_CHECK_PLUS_LOOP
    jmp COMPILE_LOOP
COMPILE_CHECK_PLUS_LOOP:
    ldi r30, low(PLUS_LOOP_NAME*2)
    ldi r31, high(PLUS_LOOP_NAME*2)
    ldi r22, low(CF3_MATCH_PLUS_LOOP)
    ldi r23, high(CF3_MATCH_PLUS_LOOP)
    jmp MATCH_CF_NAME
CF3_MATCH_PLUS_LOOP:
    brcs COMPILE_CHECK_LEAVE
    jmp COMPILE_PLUS_LOOP
COMPILE_CHECK_LEAVE:
    ldi r30, low(LEAVE_NAME*2)
    ldi r31, high(LEAVE_NAME*2)
    ldi r22, low(CF3_MATCH_LEAVE)
    ldi r23, high(CF3_MATCH_LEAVE)
    jmp MATCH_CF_NAME
CF3_MATCH_LEAVE:
    brcs COMPILE_REGULAR
    jmp COMPILE_LEAVE
COMPILE_REGULAR:
    lds r18, token_len
    cpi r18, 1
    breq CF_SAFE_SEMI_LEN
    jmp COMPILE_WORD
CF_SAFE_SEMI_LEN:
    lds r18, token
    cpi r18, ';'
    breq CF_SAFE_SEMI_TOKEN
    jmp COMPILE_WORD
CF_SAFE_SEMI_TOKEN:
    lds r18, compile_old_y
    lds r19, compile_old_y+1
    cp YL, r18
    cpc YH, r19
    breq CF_SAFE_END_DEPTH
    jmp COMPILE_ABORT
CF_SAFE_END_DEPTH:
    lds r18, compile_loop_depth
    tst r18
    breq CF_SAFE_END_OK
    jmp COMPILE_ABORT
CF_SAFE_END_OK:
    ldi r24, low(XT_EXIT)
    ldi r25, high(XT_EXIT)
    ldi r22, low(COMPILE_END_DONE)
    ldi r23, high(COMPILE_END_DONE)
    jmp RAM_COMPILE_XT_CONT
COMPILE_END_DONE:
    brcc CS_SAFE_3
    jmp COMPILE_ABORT
CS_SAFE_3:
    sts compile_mode, ZERO
    sts compile_loop_depth, ZERO
    jmp INTERPRET_NEXT
COMPILE_WORD:
    ldi r20, low(COMPILE_LOOKUP_DONE)
    ldi r21, high(COMPILE_LOOKUP_DONE)
    jmp FIND_WORD
COMPILE_LOOKUP_DONE:
    brcs COMPILE_NUMBER
    ldi r22, low(COMPILE_CELL_DONE)
    ldi r23, high(COMPILE_CELL_DONE)
    jmp RAM_COMPILE_XT_CONT
COMPILE_CELL_DONE:
    brcc CS_SAFE_4
    jmp COMPILE_ABORT
CS_SAFE_4:
    jmp INTERPRET_NEXT
COMPILE_NUMBER:
    ldi r22, low(COMPILE_NUMBER_DONE)
    ldi r23, high(COMPILE_NUMBER_DONE)
    jmp PARSE_NUMBER
COMPILE_NUMBER_DONE:
    brcc CS_SAFE_5
    jmp COMPILE_ABORT
CS_SAFE_5:
    ; Cell writer preserves r14:r15 and r22:r23.
    movw r14, r24
    ldi r24, low(LIT_RUNTIME)
    ldi r25, high(LIT_RUNTIME)
    ldi r22, low(COMPILE_LITERAL_DONE)
    ldi r23, high(COMPILE_LITERAL_DONE)
    jmp RAM_COMPILE_XT_CONT
COMPILE_LITERAL_DONE:
    brcc COMPILE_LITERAL_VALUE
    jmp COMPILE_ABORT
COMPILE_LITERAL_VALUE:
    movw r24, r14
    ldi r22, low(COMPILE_CELL_DONE)
    ldi r23, high(COMPILE_CELL_DONE)
    jmp RAM_COMPILE_XT_CONT
COMPILE_ABORT:
    ldi ZL, low(COMPILE_ABORT_RESTORED)
    ldi ZH, high(COMPILE_ABORT_RESTORED)
    movw r12, ZL
    jmp COMPILE_ROLLBACK
COMPILE_ABORT_RESTORED:
    ; A failure on the terminating semicolon needs no further discard.
    lds r18, token_len
    cpi r18, 1
    brne COMPILE_ABORT_DISCARD
    lds r18, token
    cpi r18, ';'
    breq COMPILE_ABORT_REPORT
COMPILE_ABORT_DISCARD:
    ldi r18, 1
    sts compile_discard, r18
COMPILE_ABORT_REPORT:
    jmp DEFINER_COMPILE_ERROR

COMPILE_ROLLBACK:
    lds YL, compile_old_y
    lds YH, compile_old_y+1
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
    movw ZL, r12
    ijmp

; Discard tokens across lines, including quoted strings, until a real ;.
DISCARD_TOKEN:
    lds r18, token_len
    cpi r18, 1
    brne DISCARD_CHECK_QUOTE
    lds r18, token
    cpi r18, ';'
    brne DISCARD_CONTINUE
    sts compile_discard, ZERO
    jmp INTERPRET_NEXT
DISCARD_CHECK_QUOTE:
    cpi r18, 2
    brne DISCARD_CONTINUE
    lds r18, token+1
    cpi r18, '"'
    brne DISCARD_CONTINUE
    lds r18, token
    cpi r18, '.'
    breq DISCARD_QUOTE
    cpi r18, 'S'
    brne DISCARD_CONTINUE
DISCARD_QUOTE:
    ldi r22, low(DISCARD_PARSED)
    ldi r23, high(DISCARD_PARSED)
    jmp DQ_PARSE
DISCARD_PARSED:
    brcc DISCARD_CONTINUE
    jmp INTERPRET_DONE
DISCARD_CONTINUE:
    jmp INTERPRET_NEXT
INTERPRET_UNKNOWN:
    ; Preserve existing handling of unknown interpret-mode tokens.
    ldi ZL, low(MSG_UNKNOWN*2)
    ldi ZH, high(MSG_UNKNOWN*2)
    ldi r24, low(INTERPRET_NEXT)
    ldi r25, high(INTERPRET_NEXT)
    jmp RADIO_ERROR_BURST
INTERPRET_DONE:
    lds temp, autostart_active
    tst temp
    breq INTERPRET_DONE_RF
    jmp AUTOSTART_DONE
INTERPRET_DONE_RF:
    jmp KEY_INTERPRET_RESUME

; Control-flow compilation uses the ordinary Forth DATA stack.
; Forward-branch placeholders are SRAM byte addresses. Runtime branch
; operands contain mirrored Flash BYTE addresses (SRAM address * 2).
; A balanced IF/ELSE/THEN must leave the compilation stack unchanged.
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
    rjmp CF_MATCH_RETURN
CF_NO_MATCH:
    sec
CF_MATCH_RETURN:
    movw ZL, r22
    ijmp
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

; Control compiler: direct data-stack access; r14:r15 and r16:r17 scratch.
; Cell writer preserves these pairs. No hardware-stack continuations.
CF_PATCH:
    movw XL, r24
    cpi XH, 0x30
    brlo CF3_HELP_FAIL
    cpi XH, high(RAM_DICT_END)
    brsh CF3_HELP_FAIL
    lds r24, ram_thread_here
    lds r25, ram_thread_here+1
    lsl r24
    rol r25
    st X+, r24
    st X, r25
    clc
    movw ZL, r22
    ijmp
CF_COMPILE_DEST:
    cpi r25, 0x30
    brlo CF3_HELP_FAIL
    cpi r25, high(RAM_DICT_END)
    brsh CF3_HELP_FAIL
    lsl r24
    rol r25
    jmp RAM_COMPILE_XT_CONT
CF3_HELP_FAIL:
    sec
    movw ZL, r22
    ijmp
COMPILE_IF:
    ldi r24, low(XT_0BRANCH)
    ldi r25, high(XT_0BRANCH)
    ldi r22, low(CF3_RESUME_1)
    ldi r23, high(CF3_RESUME_1)
    jmp RAM_COMPILE_XT_CONT
CF3_RESUME_1:
    brcc CF3_OK_2
    jmp COMPILE_ABORT
CF3_OK_2:
    lds r14, ram_thread_here
    lds r15, ram_thread_here+1
    clr r24
    clr r25
    ldi r22, low(CF3_RESUME_3)
    ldi r23, high(CF3_RESUME_3)
    jmp RAM_COMPILE_XT_CONT
CF3_RESUME_3:
    brcc CF3_OK_4
    jmp COMPILE_ABORT
CF3_OK_4:
    movw r24, r14
    cpi YH, high(data_stack+256)
    brlo CF3_OK_5
    jmp COMPILE_ABORT
CF3_OK_5:
    andi r25, 0x0F
    ori r25, 0x40
    st Y+, r24
    st Y+, r25
    jmp INTERPRET_NEXT
COMPILE_ELSE:
    lds r18, compile_old_y
    lds r19, compile_old_y+1
    subi r18, low(-2)
    sbci r19, high(-2)
    cp YL, r18
    cpc YH, r19
    brsh CF3_OK_6
    jmp COMPILE_ABORT
CF3_OK_6:
    movw XL, YL
    sbiw XL, 1
    ld r18, X
    andi r18, 0xF0
    cpi r18, 0x40
    breq CF3_OK_6_TYPE_OK
    jmp COMPILE_ABORT
CF3_OK_6_TYPE_OK:
    ldi r24, low(XT_BRANCH)
    ldi r25, high(XT_BRANCH)
    ldi r22, low(CF3_RESUME_7)
    ldi r23, high(CF3_RESUME_7)
    jmp RAM_COMPILE_XT_CONT
CF3_RESUME_7:
    brcc CF3_OK_8
    jmp COMPILE_ABORT
CF3_OK_8:
    lds r14, ram_thread_here
    lds r15, ram_thread_here+1
    clr r24
    clr r25
    ldi r22, low(CF3_RESUME_9)
    ldi r23, high(CF3_RESUME_9)
    jmp RAM_COMPILE_XT_CONT
CF3_RESUME_9:
    brcc CF3_OK_10
    jmp COMPILE_ABORT
CF3_OK_10:
    movw r24, r14
    ld r25, -Y
    mov r18, r25
    andi r18, 0x0F
    ori r18, 0x30
    mov r25, r18
    ld r24, -Y
    ldi r22, low(CF3_RESUME_11)
    ldi r23, high(CF3_RESUME_11)
    jmp CF_PATCH
CF3_RESUME_11:
    brcc CF3_OK_12
    jmp COMPILE_ABORT
CF3_OK_12:
    movw r24, r14
    cpi YH, high(data_stack+256)
    brlo CF3_OK_13
    jmp COMPILE_ABORT
CF3_OK_13:
    andi r25, 0x0F
    ori r25, 0x50
    st Y+, r24
    st Y+, r25
    jmp INTERPRET_NEXT
COMPILE_THEN:
    lds r18, compile_old_y
    lds r19, compile_old_y+1
    subi r18, low(-2)
    sbci r19, high(-2)
    cp YL, r18
    cpc YH, r19
    brsh CF3_OK_14
    jmp COMPILE_ABORT
CF3_OK_14:
    movw XL, YL
    sbiw XL, 1
    ld r18, X
    andi r18, 0xF0
    cpi r18, 0x40
    breq CF3_OK_14_TYPE_OK
    cpi r18, 0x50
    breq CF3_OK_14_TYPE_OK
    jmp COMPILE_ABORT
CF3_OK_14_TYPE_OK:
    ld r25, -Y
    mov r18, r25
    andi r18, 0x0F
    ori r18, 0x30
    mov r25, r18
    ld r24, -Y
    ldi r22, low(CF3_RESUME_15)
    ldi r23, high(CF3_RESUME_15)
    jmp CF_PATCH
CF3_RESUME_15:
    brcc CF3_OK_16
    jmp COMPILE_ABORT
CF3_OK_16:
    jmp INTERPRET_NEXT
COMPILE_BEGIN:
    lds r24, ram_thread_here
    lds r25, ram_thread_here+1
    cpi YH, high(data_stack+256)
    brlo CF3_OK_17
    jmp COMPILE_ABORT
CF3_OK_17:
    andi r25, 0x0F
    ori r25, 0x60
    st Y+, r24
    st Y+, r25
    jmp INTERPRET_NEXT
COMPILE_UNTIL:
    lds r18, compile_old_y
    lds r19, compile_old_y+1
    subi r18, low(-2)
    sbci r19, high(-2)
    cp YL, r18
    cpc YH, r19
    brsh CF3_OK_18
    jmp COMPILE_ABORT
CF3_OK_18:
    movw XL, YL
    sbiw XL, 1
    ld r18, X
    andi r18, 0xF0
    cpi r18, 0x60
    breq CF3_OK_18_TYPE_OK
    jmp COMPILE_ABORT
CF3_OK_18_TYPE_OK:
    ld r15, -Y
    mov r18, r15
    andi r18, 0x0F
    ori r18, 0x30
    mov r15, r18
    ld r14, -Y
    ldi r24, low(XT_0BRANCH)
    ldi r25, high(XT_0BRANCH)
    ldi r22, low(CF3_RESUME_19)
    ldi r23, high(CF3_RESUME_19)
    jmp RAM_COMPILE_XT_CONT
CF3_RESUME_19:
    brcc CF3_OK_20
    jmp COMPILE_ABORT
CF3_OK_20:
    movw r24, r14
    ldi r22, low(CF3_RESUME_21)
    ldi r23, high(CF3_RESUME_21)
    jmp CF_COMPILE_DEST
CF3_RESUME_21:
    brcc CF3_OK_22
    jmp COMPILE_ABORT
CF3_OK_22:
    jmp INTERPRET_NEXT
COMPILE_AGAIN:
    lds r18, compile_old_y
    lds r19, compile_old_y+1
    subi r18, low(-2)
    sbci r19, high(-2)
    cp YL, r18
    cpc YH, r19
    brsh CF3_OK_23
    jmp COMPILE_ABORT
CF3_OK_23:
    movw XL, YL
    sbiw XL, 1
    ld r18, X
    andi r18, 0xF0
    cpi r18, 0x60
    breq CF3_OK_23_TYPE_OK
    jmp COMPILE_ABORT
CF3_OK_23_TYPE_OK:
    ld r15, -Y
    mov r18, r15
    andi r18, 0x0F
    ori r18, 0x30
    mov r15, r18
    ld r14, -Y
    ldi r24, low(XT_BRANCH)
    ldi r25, high(XT_BRANCH)
    ldi r22, low(CF3_RESUME_24)
    ldi r23, high(CF3_RESUME_24)
    jmp RAM_COMPILE_XT_CONT
CF3_RESUME_24:
    brcc CF3_OK_25
    jmp COMPILE_ABORT
CF3_OK_25:
    movw r24, r14
    ldi r22, low(CF3_RESUME_26)
    ldi r23, high(CF3_RESUME_26)
    jmp CF_COMPILE_DEST
CF3_RESUME_26:
    brcc CF3_OK_27
    jmp COMPILE_ABORT
CF3_OK_27:
    jmp INTERPRET_NEXT
COMPILE_WHILE:
    lds r18, compile_old_y
    lds r19, compile_old_y+1
    subi r18, low(-2)
    sbci r19, high(-2)
    cp YL, r18
    cpc YH, r19
    brsh CF3_OK_28
    jmp COMPILE_ABORT
CF3_OK_28:
    movw XL, YL
    sbiw XL, 1
    ld r18, X
    andi r18, 0xF0
    cpi r18, 0x60
    breq CF3_OK_28_TYPE_OK
    jmp COMPILE_ABORT
CF3_OK_28_TYPE_OK:
    ld r17, -Y
    ld r16, -Y
    ldi r24, low(XT_0BRANCH)
    ldi r25, high(XT_0BRANCH)
    ldi r22, low(CF3_RESUME_29)
    ldi r23, high(CF3_RESUME_29)
    jmp RAM_COMPILE_XT_CONT
CF3_RESUME_29:
    brcc CF3_OK_30
    jmp COMPILE_ABORT
CF3_OK_30:
    lds r14, ram_thread_here
    lds r15, ram_thread_here+1
    clr r24
    clr r25
    ldi r22, low(CF3_RESUME_31)
    ldi r23, high(CF3_RESUME_31)
    jmp RAM_COMPILE_XT_CONT
CF3_RESUME_31:
    brcc CF3_OK_32
    jmp COMPILE_ABORT
CF3_OK_32:
    movw r24, r14
    cpi YH, high(data_stack+256)
    brlo CF3_OK_33
    jmp COMPILE_ABORT
CF3_OK_33:
    andi r25, 0x0F
    ori r25, 0x70
    st Y+, r24
    st Y+, r25
    movw r24, r16
    cpi YH, high(data_stack+256)
    brlo CF3_OK_34
    jmp COMPILE_ABORT
CF3_OK_34:
    st Y+, r24
    st Y+, r25
    jmp INTERPRET_NEXT
COMPILE_REPEAT:
    lds r18, compile_old_y
    lds r19, compile_old_y+1
    subi r18, low(-4)
    sbci r19, high(-4)
    cp YL, r18
    cpc YH, r19
    brsh CF3_OK_35
    jmp COMPILE_ABORT
CF3_OK_35:
    movw XL, YL
    sbiw XL, 1
    ld r18, X
    andi r18, 0xF0
    cpi r18, 0x60
    breq CF3_OK_35_TYPE_OK
    jmp COMPILE_ABORT
CF3_OK_35_TYPE_OK:
    movw XL, YL
    sbiw XL, 3
    ld r18, X
    andi r18, 0xF0
    cpi r18, 0x70
    breq CF3_OK_35_TYPE_OK_TYPE_OK
    jmp COMPILE_ABORT
CF3_OK_35_TYPE_OK_TYPE_OK:
    ld r15, -Y
    mov r18, r15
    andi r18, 0x0F
    ori r18, 0x30
    mov r15, r18
    ld r14, -Y
    ld r17, -Y
    andi r17, 0x0F
    ori r17, 0x30
    ld r16, -Y
    ldi r24, low(XT_BRANCH)
    ldi r25, high(XT_BRANCH)
    ldi r22, low(CF3_RESUME_36)
    ldi r23, high(CF3_RESUME_36)
    jmp RAM_COMPILE_XT_CONT
CF3_RESUME_36:
    brcc CF3_OK_37
    jmp COMPILE_ABORT
CF3_OK_37:
    movw r24, r14
    ldi r22, low(CF3_RESUME_38)
    ldi r23, high(CF3_RESUME_38)
    jmp CF_COMPILE_DEST
CF3_RESUME_38:
    brcc CF3_OK_39
    jmp COMPILE_ABORT
CF3_OK_39:
    movw r24, r16
    ldi r22, low(CF3_RESUME_40)
    ldi r23, high(CF3_RESUME_40)
    jmp CF_PATCH
CF3_RESUME_40:
    brcc CF3_OK_41
    jmp COMPILE_ABORT
CF3_OK_41:
    jmp INTERPRET_NEXT
COMPILE_DO:
    clr r24
    clr r25
    cpi YH, high(data_stack+256)
    brlo CF3_OK_42
    jmp COMPILE_ABORT
CF3_OK_42:
    st Y+, r24
    st Y+, r25
    ldi r24, low(XT_DO_RUNTIME)
    ldi r25, high(XT_DO_RUNTIME)
    ldi r22, low(CF3_RESUME_43)
    ldi r23, high(CF3_RESUME_43)
    jmp RAM_COMPILE_XT_CONT
CF3_RESUME_43:
    brcc CF3_OK_44
    jmp COMPILE_ABORT
CF3_OK_44:
    jmp CF_LOOP_BODY_START
COMPILE_QDO:
    ldi r24, low(XT_QDO_RUNTIME)
    ldi r25, high(XT_QDO_RUNTIME)
    ldi r22, low(CF3_RESUME_45)
    ldi r23, high(CF3_RESUME_45)
    jmp RAM_COMPILE_XT_CONT
CF3_RESUME_45:
    brcc CF3_OK_46
    jmp COMPILE_ABORT
CF3_OK_46:
    lds r14, ram_thread_here
    lds r15, ram_thread_here+1
    clr r24
    clr r25
    ldi r22, low(CF3_RESUME_47)
    ldi r23, high(CF3_RESUME_47)
    jmp RAM_COMPILE_XT_CONT
CF3_RESUME_47:
    brcc CF3_OK_48
    jmp COMPILE_ABORT
CF3_OK_48:
    movw r24, r14
    cpi YH, high(data_stack+256)
    brlo CF3_OK_49
    jmp COMPILE_ABORT
CF3_OK_49:
    st Y+, r24
    st Y+, r25
CF_LOOP_BODY_START:
    lds r24, ram_thread_here
    lds r25, ram_thread_here+1
    cpi YH, high(data_stack+256)
    brlo CF3_OK_50
    jmp COMPILE_ABORT
CF3_OK_50:
    st Y+, r24
    st Y+, r25
    clr r24
    clr r25
    cpi YH, high(data_stack+256)
    brlo CF3_OK_51
    jmp COMPILE_ABORT
CF3_OK_51:
    st Y+, r24
    st Y+, r25
    lds r18, compile_loop_depth
    cpi r18, 8
    brlo CF3_OK_52
    jmp COMPILE_ABORT
CF3_OK_52:
    ldi r26, low(compile_loop_heads)
    ldi r27, high(compile_loop_heads)
    lsl r18
    add XL, r18
    adc XH, ZERO
    movw r24, YL
    sbiw r24, 2
    st X+, r24
    st X, r25
    lds r18, compile_loop_depth
    inc r18
    sts compile_loop_depth, r18
    jmp INTERPRET_NEXT
COMPILE_LEAVE:
    lds r18, compile_loop_depth
    tst r18
    brne CF3_OK_53
    jmp COMPILE_ABORT
CF3_OK_53:
    dec r18
    lsl r18
    ldi r26, low(compile_loop_heads)
    ldi r27, high(compile_loop_heads)
    add XL, r18
    adc XH, ZERO
    ld r16, X+
    ld r17, X
    ldi r24, low(XT_UNLOOP)
    ldi r25, high(XT_UNLOOP)
    ldi r22, low(CF3_RESUME_54)
    ldi r23, high(CF3_RESUME_54)
    jmp RAM_COMPILE_XT_CONT
CF3_RESUME_54:
    brcc CF3_OK_55
    jmp COMPILE_ABORT
CF3_OK_55:
    ldi r24, low(XT_BRANCH)
    ldi r25, high(XT_BRANCH)
    ldi r22, low(CF3_RESUME_56)
    ldi r23, high(CF3_RESUME_56)
    jmp RAM_COMPILE_XT_CONT
CF3_RESUME_56:
    brcc CF3_OK_57
    jmp COMPILE_ABORT
CF3_OK_57:
    lds r14, ram_thread_here
    lds r15, ram_thread_here+1
    clr r24
    clr r25
    ldi r22, low(CF3_RESUME_58)
    ldi r23, high(CF3_RESUME_58)
    jmp RAM_COMPILE_XT_CONT
CF3_RESUME_58:
    brcc CF3_OK_59
    jmp COMPILE_ABORT
CF3_OK_59:
    movw r24, r14
    movw XL, r16
    ld r18, X+
    ld r19, X
    movw XL, r24
    st X+, r18
    st X, r19
    movw XL, r16
    st X+, r24
    st X, r25
    jmp INTERPRET_NEXT
COMPILE_LOOP:
    ldi r24, low(XT_LOOP_RUNTIME)
    ldi r25, high(XT_LOOP_RUNTIME)
    rjmp CF_COMPILE_COUNTED_LOOP
COMPILE_PLUS_LOOP:
    ldi r24, low(XT_PLUS_LOOP_RUNTIME)
    ldi r25, high(XT_PLUS_LOOP_RUNTIME)
CF_COMPILE_COUNTED_LOOP:
    lds r18, compile_old_y
    lds r19, compile_old_y+1
    subi r18, low(-6)
    sbci r19, high(-6)
    cp YL, r18
    cpc YH, r19
    brsh CF3_OK_60
    jmp COMPILE_ABORT
CF3_OK_60:
    lds r18, compile_loop_depth
    tst r18
    brne CF_SAFE_LOOP_ACTIVE
    jmp COMPILE_ABORT
CF_SAFE_LOOP_ACTIVE:
    dec r18
    lsl r18
    ldi XL, low(compile_loop_heads)
    ldi XH, high(compile_loop_heads)
    add XL, r18
    adc XH, ZERO
    ld r18, X+
    ld r19, X
    movw ZL, YL
    sbiw ZL, 2
    cp ZL, r18
    cpc ZH, r19
    breq CF_SAFE_LOOP_MATCH
    jmp COMPILE_ABORT
CF_SAFE_LOOP_MATCH:
    ld r17, -Y
    ld r16, -Y
    ld r15, -Y
    ld r14, -Y
    ldi r22, low(CF3_RESUME_61)
    ldi r23, high(CF3_RESUME_61)
    jmp RAM_COMPILE_XT_CONT
CF3_RESUME_61:
    brcc CF3_OK_62
    jmp COMPILE_ABORT
CF3_OK_62:
    movw r24, r14
    ldi r22, low(CF3_RESUME_63)
    ldi r23, high(CF3_RESUME_63)
    jmp CF_COMPILE_DEST
CF3_RESUME_63:
    brcc CF3_OK_64
    jmp COMPILE_ABORT
CF3_OK_64:
    ld r25, -Y
    ld r24, -Y
    mov r18, r24
    or r18, r25
    breq CF_LOOP_LEAVE_NEXT
    ldi r22, low(CF3_RESUME_65)
    ldi r23, high(CF3_RESUME_65)
    jmp CF_PATCH
CF3_RESUME_65:
    brcc CF3_OK_66
    jmp COMPILE_ABORT
CF3_OK_66:
CF_LOOP_LEAVE_NEXT:
    mov r18, r16
    or r18, r17
    breq CF_LOOP_PATCH_DONE
    movw XL, r16
    ld r16, X+
    ld r17, X
    movw r24, r26
    sbiw r24, 1
    ldi r22, low(CF3_RESUME_67)
    ldi r23, high(CF3_RESUME_67)
    jmp CF_PATCH
CF3_RESUME_67:
    brcc CF3_OK_68
    jmp COMPILE_ABORT
CF3_OK_68:
    rjmp CF_LOOP_LEAVE_NEXT
CF_LOOP_PATCH_DONE:
    lds r18, compile_loop_depth
    tst r18
    brne CF3_OK_69
    jmp COMPILE_ABORT
CF3_OK_69:
    dec r18
    sts compile_loop_depth, r18
    jmp INTERPRET_NEXT

 ; Inline operands use mirrored RAM byte IP 0x6000..0x6FFF (+4 per cell),
; or actual Flash byte IP (+2 per cell). Flash branch targets are
; absolute Flash BYTE addresses, matching NEXT's representation.
INLINE_SKIP_NEXT:
    ; Offset 0 = Flash (+2 bytes), offset 1 = mirrored RAM (+4 bytes).
    ; No operand memory access is needed when skipping a cell.
    mov r24, INLINE_OFFSET
    inc r24
    lsl r24
    add r2, r24
    adc r3, ZERO
    jmp NEXT

BRANCH_RUNTIME:
    ; Select by the trampoline-supplied offset, never by address range.
    ldi ZL, low(BRANCH_READ_SELECT)
    ldi ZH, high(BRANCH_READ_SELECT)
    add ZL, INLINE_OFFSET
    adc ZH, ZERO
    ijmp
BRANCH_READ_SELECT:
    rjmp BRANCH_FROM_FLASH
    rjmp BRANCH_FROM_RAM
BRANCH_FROM_RAM:
    movw XL, r2
    lsr XH
    ror XL
    andi XL, 0xFE
    ld r24, X+
    ld r25, X
    ; Stored destinations retain the original even mirrored byte format.
    adiw r24, 2
    movw r2, r24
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
    ldi r18, high(data_stack+4)
    cpi YL, low(data_stack+4)
    cpc YH, r18
    brsh QDO_HAVE_ARGS
    jmp WORD_UNDERFLOW_NEXT
QDO_HAVE_ARGS:
    ld r13, -Y                ; start high
    ld r12, -Y
    ld r15, -Y                ; limit high
    ld r14, -Y
    cp r12, r14
    cpc r13, r15
    brne QDO_ENTER
    jmp BRANCH_RUNTIME       ; inline forward target
QDO_ENTER:
    ; Advance past the inline target before creating the frame.
    mov r24, INLINE_OFFSET
    inc r24
    lsl r24
    add r2, r24
    adc r3, ZERO
    clr INLINE_OFFSET
    movw r26, FRP_L
    cpi r27, high(return_stack)
    brne DO_RSTACK_FULL
    cpi r26, 0xFC
    brsh DO_RSTACK_FULL
    rjmp DO_PUSH_FRAME

DO_RUNTIME:
    ldi r18, high(data_stack+4)
    cpi YL, low(data_stack+4)
    cpc YH, r18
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
    ld r13, -Y
    ld r12, -Y
    ld r15, -Y
    ld r14, -Y
DO_PUSH_FRAME:
    movw r26, FRP_L
    st X+, r12
    st X+, r13
    st X+, r14
    st X+, r15
    movw FRP_L, r26
    jmp NEXT
DO_RSTACK_FULL:
    jmp RETURN_OVERFLOW_NEXT

; +LOOP ( n -- ) advances the innermost index by a signed cell.
; Crossing is detected by the sign change of (index - limit), in
; 16-bit modular arithmetic. This handles positive and negative steps,
; including increments that do not land exactly on the limit.
PLUS_LOOP_RUNTIME:
    ldi r18, high(data_stack+0)
    cpi YL, low(data_stack+0)
    cpc YH, r18
    brne PLUS_LOOP_HAS_STEP
    jmp WORD_UNDERFLOW_NEXT
PLUS_LOOP_HAS_STEP:
    movw XL, FRP_L
    cpi XH, high(return_stack)
    brne PLUS_LOOP_FRAME_PRESENT
    cpi XL, 4
    brsh PLUS_LOOP_FRAME_PRESENT
    jmp RETURN_UNDERFLOW_NEXT
PLUS_LOOP_FRAME_PRESENT:
    ld r23, -Y                ; signed increment high
    ld r22, -Y                ; X still holds FRP
    ld r21, -X               ; limit high
    ld r20, -X
    ld r25, -X               ; old index high
    ld r24, -X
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
    ; X already points to the beginning of the current frame.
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
    jmp RETURN_UNDERFLOW_NEXT
LOOP_FRAME_PRESENT:
    ld r21, -X
    ld r20, -X
    ld r25, -X
    ld r24, -X
    adiw r24, 1
    cp r24, r20
    cpc r25, r21
    breq LOOP_FINISHED
    ; X already points to the frame's first cell.
    st X+, r24
    st X, r25
    jmp BRANCH_RUNTIME
LOOP_FINISHED:
    ; Drop index and limit, preserving the caller's saved IP.
    movw r26, FRP_L
    sbiw r26, 4
    movw FRP_L, r26
    jmp INLINE_SKIP_NEXT

ZBRANCH_RUNTIME:
    ldi r16, high(data_stack)
    cpi YL, low(data_stack)
    cpc YH, r16
    breq ZBRANCH_UNDERFLOW
    ld r25, -Y
    ld r24, -Y
    or r24, r25
    brne ZBRANCH_NOT_ZERO
    jmp BRANCH_RUNTIME
ZBRANCH_NOT_ZERO:
    jmp INLINE_SKIP_NEXT
ZBRANCH_UNDERFLOW:
    jmp WORD_UNDERFLOW_NEXT

; CONSTANT ( x "name" -- ): create a RAM entry that pushes x.
CONSTANT_WORD:
    ; Require a value before consuming the name or changing dictionary.
    ldi r18, high(data_stack+0)
    cpi YL, low(data_stack+0)
    cpc YH, r18
    brne DEF_BRANCH_166_CONSTANT_WORD
    jmp CONST_BAD
DEF_BRANCH_166_CONSTANT_WORD:
    ldi r22, low(CONST_TOKEN_DONE)
    ldi r23, high(CONST_TOKEN_DONE)
    jmp TOKEN_NEXT_CONT
CONST_TOKEN_DONE:
    brcc DEF_BRANCH_298_CONSTANT_WORD
    jmp CONST_BAD
DEF_BRANCH_298_CONSTANT_WORD:
    lds r18, token_len
    tst r18
    brne DEF_BRANCH_352_CONSTANT_WORD
    jmp CONST_BAD
DEF_BRANCH_352_CONSTANT_WORD:
    ; RAM_CREATE checks alignment and capacity before committing.

    ; RAM_CREATE leaves at least four bytes for code field and value.
    ldi ZL, low(CONST_CREATE_DONE)
    ldi ZH, high(CONST_CREATE_DONE)
    movw r12, ZL
    jmp RAM_CREATE
CONST_CREATE_DONE:
    brcc DEF_BRANCH_878_CONSTANT_WORD
    jmp CONST_BAD
DEF_BRANCH_878_CONSTANT_WORD:
    ld r25, -Y
    ld r24, -Y
    ; Stack depth was checked above.
    lds XL, ram_here
    lds XH, ram_here+1
    ldi r18, low(RAM_DOCON)
    st X+, r18
    ldi r18, high(RAM_DOCON)
    st X+, r18
    st X+, r24
    st X+, r25
    sts ram_here, XL
    sts ram_here+1, XH
    sts ram_thread_here, XL
    sts ram_thread_here+1, XH
    jmp INTERPRET_NEXT
CONST_BAD:
    jmp DEFINER_COMPILE_ERROR

; VARIABLE ( "name" -- ): create a named, zero-initialised 16-bit cell.
; Reuses the CREATE code field RAM_DOVAR, so execution returns the
; address of the cell, and @ / ! access its contents.
VARIABLE_WORD:
    ldi r22, low(VAR_TOKEN_DONE)
    ldi r23, high(VAR_TOKEN_DONE)
    jmp TOKEN_NEXT_CONT
VAR_TOKEN_DONE:
    brcc DEF_BRANCH_123_VARIABLE_WORD
    jmp VAR_BAD
DEF_BRANCH_123_VARIABLE_WORD:
    lds r18, token_len
    tst r18
    brne DEF_BRANCH_175_VARIABLE_WORD
    jmp VAR_BAD
DEF_BRANCH_175_VARIABLE_WORD:
    ; RAM_CREATE checks alignment and capacity before committing.

    ; RAM_CREATE reserves space for the 2-byte code field and 2-byte cell.
    ldi ZL, low(VAR_CREATE_DONE)
    ldi ZH, high(VAR_CREATE_DONE)
    movw r12, ZL
    jmp RAM_CREATE
VAR_CREATE_DONE:
    brcc DEF_BRANCH_717_VARIABLE_WORD
    jmp VAR_BAD
DEF_BRANCH_717_VARIABLE_WORD:
    lds XL, ram_here
    lds XH, ram_here+1
    ldi r18, low(RAM_DOVAR)
    st X+, r18
    ldi r18, high(RAM_DOVAR)
    st X+, r18
    clr r18
    st X+, r18
    st X+, r18
    sts ram_here, XL
    sts ram_here+1, XH
    sts ram_thread_here, XL
    sts ram_thread_here+1, XH
    jmp INTERPRET_NEXT
VAR_BAD:
    jmp DEFINER_COMPILE_ERROR

; CREATE name --  (execution of name leaves its data-field address).
; The code field contains the Flash word address RAM_DOVAR.
CREATE_WORD:
    ldi r22, low(CW_TOKEN_DONE)
    ldi r23, high(CW_TOKEN_DONE)
    jmp TOKEN_NEXT_CONT
CW_TOKEN_DONE:
    brcc DEF_BRANCH_118_CREATE_WORD
    jmp CW_BAD
DEF_BRANCH_118_CREATE_WORD:
    lds r18, token_len
    tst r18
    brne DEF_BRANCH_169_CREATE_WORD
    jmp CW_BAD
DEF_BRANCH_169_CREATE_WORD:
    ; RAM_CREATE checks alignment and capacity before committing.

    ldi ZL, low(CW_CREATE_DONE)
    ldi ZH, high(CW_CREATE_DONE)
    movw r12, ZL
    jmp RAM_CREATE
CW_CREATE_DONE:
    brcc DEF_BRANCH_625_CREATE_WORD
    jmp CW_BAD
DEF_BRANCH_625_CREATE_WORD:
    lds XL, ram_here
    lds XH, ram_here+1
    ; RAM_CREATE reserves 4 bytes for code field and minimum body.
    ldi r18, low(RAM_DOVAR)
    st X+, r18
    ldi r18, high(RAM_DOVAR)
    st X+, r18
    sts ram_here, XL
    sts ram_here+1, XH
    sts ram_thread_here, XL
    sts ram_thread_here+1, XH
    jmp INTERPRET_NEXT
CW_BAD:
    jmp DEFINER_COMPILE_ERROR

BEGIN_COLON:
    ; TOKEN_NEXT_CONT reads the definition name (except startup bootstrap).
    lds r18, compile_mode
    cpi r18, 2
    breq BEGIN_NAME_READY
    ldi r22, low(BEGIN_TOKEN_DONE)
    ldi r23, high(BEGIN_TOKEN_DONE)
    jmp TOKEN_NEXT_CONT
BEGIN_TOKEN_DONE:
    brcc BEGIN_NAME_READY
    jmp BEGIN_FAIL
BEGIN_NAME_READY:
    lds r18, token_len
    tst r18
    brne BEGIN_NAME_NONEMPTY
    jmp BEGIN_FAIL
BEGIN_NAME_NONEMPTY:
    sts compile_old_y, YL
    sts compile_old_y+1, YH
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
    ; RAM_CREATE checks alignment and capacity before committing.

    ; Create the header at the current unified dictionary pointer.
    ; RAM_CREATE ensures room for the header, entry code field and EXIT.
    ; Its XT is the byte address immediately following the header.
    ldi ZL, low(BEGIN_CREATE_DONE)
    ldi ZH, high(BEGIN_CREATE_DONE)
    movw r12, ZL
    jmp RAM_CREATE
BEGIN_CREATE_DONE:
    brcc DEF_BRANCH_1579_BEGIN_COLON
    jmp BEGIN_ALLOC_FAIL
DEF_BRANCH_1579_BEGIN_COLON:
    lds XL, ram_thread_here
    lds XH, ram_thread_here+1
    ldi r18, low(RAM_DOCOL)
    st X+, r18
    ldi r18, high(RAM_DOCOL)
    st X+, r18
    sts ram_thread_here, XL
    sts ram_thread_here+1, XH
    sts ram_here, XL
    sts ram_here+1, XH
    clr r18
    sts compile_loop_depth, r18
    ldi r18, 1
    sts compile_mode, r18
    jmp INTERPRET_NEXT
BEGIN_ALLOC_FAIL:
    ldi ZL, low(BEGIN_ROLLBACK_DONE)
    ldi ZH, high(BEGIN_ROLLBACK_DONE)
    movw r12, ZL
    jmp COMPILE_ROLLBACK
BEGIN_ROLLBACK_DONE:
    ldi r18, 1
    sts compile_discard, r18
    jmp DEFINER_COMPILE_ERROR
BEGIN_FAIL:
    ldi ZL, low(MSG_UNKNOWN*2)
    ldi ZH, high(MSG_UNKNOWN*2)
    jmp DEFINER_ERROR_SEND

DEFINER_COMPILE_ERROR:
    lds r18, compile_dict_full
    tst r18
    breq DEFINER_UNKNOWN
    ldi ZL, low(MSG_DICT_FULL*2)
    ldi ZH, high(MSG_DICT_FULL*2)
    rjmp DEFINER_ERROR_SEND
DEFINER_UNKNOWN:
    ldi ZL, low(MSG_UNKNOWN*2)
    ldi ZH, high(MSG_UNKNOWN*2)
DEFINER_ERROR_SEND:
    ldi r24, low(INTERPRET_NEXT)
    ldi r25, high(INTERPRET_NEXT)
    jmp RADIO_ERROR_BURST

READ_REG:
    call CSN_LOW
    mov temp, regnum
    call SPI_BYTE
    ldi temp, 0xFF
    call SPI_BYTE
    call CSN_HIGH
    ret
WRITE_REG:
    call CSN_LOW
    mov temp, regnum
    ori temp, 0x20
    call SPI_BYTE
    mov temp, value
    call SPI_BYTE
    call CSN_HIGH
    ret
WRITE_ADDRESS:
    call CSN_LOW
    mov temp, regnum
    ori temp, 0x20
    call SPI_BYTE
    ldi count, 5
ADDRESS_LOOP:
    lpm temp, Z+
    call SPI_BYTE
    dec count
    brne ADDRESS_LOOP
    call CSN_HIGH
    ret
COMMAND:
    call CSN_LOW
    call SPI_BYTE
    call CSN_HIGH
    ret
CE_LOW:
    ldi r19, CE_MASK
    sts PORTA_OUTCLR, r19
    ret
CE_HIGH:
    ldi r19, CE_MASK
    sts PORTA_OUTSET, r19
    ret
CSN_LOW:
    ldi r19, CSN_MASK
    sts PORTE_OUTCLR, r19
    ret
CSN_HIGH:
    ldi r19, CSN_MASK
    sts PORTE_OUTSET, r19
    ret
SPI_BYTE:
    sts SPI0_DATA, temp
SPI_WAIT:
    lds r19, SPI0_INTFLAGS
    sbrs r19, 7
    rjmp SPI_WAIT
    lds temp, SPI0_DATA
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
    .db "Forth RF ATmega4809 v0.11a FLASH-SAVE",13,10,0
MSG_OK:
    .db " ok",13,10,0,0
MSG_DICT_FULL:
    .db " RAM dictionary full",13,10,0
MSG_UNKNOWN:
    .db " ? ",0,0
MSG_UNDER:
    .db " stack underflow",13,10,0,0
MSG_OVER:
    .db " stack overflow",13,10,0,0
MSG_RETURN_UNDER:
    .db " return stack underflow",13,10,0
MSG_RETURN_OVER:
    .db " return stack overflow",13,10,0,0
MSG_DIV_ZERO:
    .db " division by zero",13,10,0
MSG_ARITH_OVER:
    .db " arithmetic overflow",13,10,0,0
MSG_ALLOT_INVALID:
    .db " invalid ALLOT size",13,10,0
MSG_STACK:
    .db 13,10,0,0


; 16-bit decimal place values, little-endian
DEC_POWERS:
    .dw 10000,1000,100,10,1

; K4 (PB2) bypasses the newest Flash AUTOSTARTS definition.
AUTOSTART_CHECK:
    ldi temp, 0x04
    sts PORTB_DIRCLR, temp
    ldi temp, 0x08
    sts PORTB_PIN2CTRL, temp
    ldi ticks, 20
    call DELAY_MS
    lds temp, PORTB_IN
    sbrs temp, 2
    jmp RESET_RF_START
    ldi ZL, low(AUTOSTART_NAME*2)
    ldi ZH, high(AUTOSTART_NAME*2)
    ldi XL, low(token)
    ldi XH, high(token)
    ldi r17, 10
    sts token_len, r17
AUTOSTART_COPY:
    lpm temp, Z+
    st X+, temp
    dec r17
    brne AUTOSTART_COPY
    st X, ZERO
    ldi r20, low(AUTOSTART_LOOKUP_DONE)
    ldi r21, high(AUTOSTART_LOOKUP_DONE)
    jmp FIND_FLASH_WORD
AUTOSTART_LOOKUP_DONE:
    brcc AUTOSTART_RUN
    jmp AUTOSTART_DONE
AUTOSTART_RUN:
    ldi temp, 1
    sts autostart_active, temp
    sts tib, ZERO
    ldi r18, low(AUTOSTART_THREAD*2)
    ldi r19, high(AUTOSTART_THREAD*2)
    clr INLINE_OFFSET
    movw r2, r18
    movw ZL, r24
AUTOSTART_EXECUTE:
    ijmp
AUTOSTART_THREAD:
    .dw AUTOSTART_DONE
AUTOSTART_DONE:
    sts autostart_active, ZERO
    sts token_len, ZERO
    sts token, ZERO
    sts tib_len, ZERO
    sts parse_pos, ZERO
    sts tib, ZERO
    jmp RESET_RF_START
AUTOSTART_NAME:
    .db "AUTOSTARTS"
