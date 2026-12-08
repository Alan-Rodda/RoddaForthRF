; ------------------------------------------------------------
; Threaded execution engine
;
; IP is held in r3:r2 (Flash byte address).
; NEXT fetches word-address XTs from Flash at byte-address IP.
; XTs dispatch by IJMP; Forth primitives continue via NEXT.
; Hardware CALL/RET is confined to peripheral driver internals.
; DOCOL/EXIT use the software Forth return stack.
; The ATmega4809 uses a 2-byte hardware return address.
; ------------------------------------------------------------
RUN_XT:
    ; Enter by JMP with XT (Flash word address) in r25:r24.
    ; The outer continuation is an ordinary Flash token cell.
    ldi r18, low(INTERPRETER_THREAD*2)
    ldi r19, high(INTERPRETER_THREAD*2)
    clr INLINE_OFFSET
    movw r2, r18
    movw ZL, r24
    ijmp

INTERPRETER_THREAD:
    .dw RETURN_TO_INTERPRETER
RETURN_TO_INTERPRETER:
    jmp INTERPRET_NEXT

NEXT:
    ; All continuations are token cells in Flash, including odd RAM slots.
    clr INLINE_OFFSET
NEXT_FLASH:
    movw ZL, r2
    lpm r18, Z+
    lpm r19, Z+
    movw r2, ZL
    movw ZL, r18
    ijmp

DOCOL:
    ; Reserve two bytes; FRP offset FE is the last valid starting position.
    mov temp, FRP_L
    cpi temp, 0xFE
    brlo DOCOL_OK
DOCOL_OVERFLOW:
    jmp RETURN_OVERFLOW_NEXT
DOCOL_OK:
    ; Z contains XT of colon definition, still intact after JMP.
    ; Save the caller's byte-addressed IP to the Forth return stack.
    movw r26, FRP_L
    st X+, r2
    st X+, r3
    movw FRP_L, r26
    ; Body begins two Flash WORDs after JMP DOCOL.
    adiw ZL, 2
    lsl ZL
    rol ZH
    movw r2, ZL
    rjmp NEXT

 ; Unified RAM dictionary allocator: header directly precedes code field/body.
; RAM_CREATE: token/token_len supply name; XT is computed as end of header.
; Appends link, length, name, alignment padding and XT into RAM_DICT_BASE..RAM_DICT_END-1.
; C=0 success, C=1 no space. Does not modify LATEST on failure.
RAM_CREATE:
    ; Required bytes = 2(link)+1(length)+name+pad+2(XT).
    lds r17, token_len
    mov r18, r17
    andi r18, 1
    breq RC_EVEN
    ldi r18, 0
    rjmp RC_SIZE
RC_EVEN:
    ldi r18, 1
RC_SIZE:
    ldi r19, 5
    add r19, r17
    add r19, r18
    lds XL, ram_here
    lds XH, ram_here+1
    ; Align only the working pointer; do not publish HERE yet.
    sbrc XL, 0
    adiw XL, 1
    movw r20, XL
    add r20, r19
    ldi r18, 0
    adc r21, r18
    ; Leave four bytes for code field and minimum EXIT cell.
    ; Header end must be <= RAM_DICT_END - 4.
    ldi r22, high(RAM_DICT_END - 4)
    cp r21, r22
    brlo RC_ROOM
    brne RC_FULL
    ldi r22, low(RAM_DICT_END - 4)
    cp r20, r22
    breq RC_ROOM
    brsh RC_FULL
RC_ROOM:
    ; Capacity is proven. Zero any alignment byte before writing header.
    lds r18, ram_here
    sbrs r18, 0
    rjmp RC_PAD_DONE
    clr r18
    st -X, r18
    adiw XL, 1
RC_PAD_DONE:
    ; Entry XT is the code field address immediately after this header.
    movw r24, r20
    ; r20:r21 and r24:r25 are untouched by the header copy.
    lds r18, ram_latest
    st X+, r18
    lds r18, ram_latest+1
    st X+, r18
    st X+, r17
    ldi ZL, low(token)
    ldi ZH, high(token)
RC_COPY:
    tst r17
    breq RC_NAME_DONE
    ld r18, Z+
    st X+, r18
    dec r17
    rjmp RC_COPY
RC_NAME_DONE:
    lds r18, token_len
    sbrc r18, 0
    rjmp RC_NO_PAD
    clr r18
    st X+, r18
RC_NO_PAD:
    st X+, r24
    st X+, r25
    sts ram_here, r20
    sts ram_here+1, r21
    sts ram_thread_here, r20
    sts ram_thread_here+1, r21
    ; Header start = new end - allocated size, computed from token length.
    lds r18, token_len
    ldi r19, 5
    add r19, r18
    sbrs r18, 0
    inc r19
    sub r20, r19
    clr r18
    sbc r21, r18
    sts ram_latest, r20
    sts ram_latest+1, r21
    clc
    movw ZL, r12
    ijmp
RC_FULL:
    ldi r18, 1
    sts compile_dict_full, r18
    sec
    movw ZL, r12
    ijmp

; Jump-based cell writer: r22:r23 continuation, preserves r14:r15.
RAM_COMPILE_XT_CONT:
    lds XL, ram_thread_here
    lds XH, ram_thread_here+1
    cpi XH, high(RAM_DICT_END)
    brsh RCT_CONT_FULL
    cpi XH, RAM_DICT_LAST_PAGE
    brne RCT_CONT_STORE
    cpi XL, 0xFF
    brsh RCT_CONT_FULL
RCT_CONT_STORE:
    st X+, r24
    st X+, r25
    sts ram_thread_here, XL
    sts ram_thread_here+1, XH
    sts ram_here, XL
    sts ram_here+1, XH
    clc
    movw ZL, r22
    ijmp
RCT_CONT_FULL:
    ldi r18, 1
    sts compile_dict_full, r18
    sec
    movw ZL, r22
    ijmp

; Initialise an empty RAM dictionary; user definitions are entered at the terminal.
INIT_RAM_DICTIONARY:
    clr r18
    sts ram_latest, r18
    sts ram_latest+1, r18
    sts compile_mode, r18
    sts compile_discard, r18
    sts compile_dict_full, r18
    ldi r18, low(RAM_DICT_BASE)
    sts ram_thread_here, r18
    ldi r18, high(RAM_DICT_BASE)
    sts ram_thread_here+1, r18
    ldi r18, low(RAM_DICT_BASE)
    sts ram_here, r18
    ldi r18, high(RAM_DICT_BASE)
    sts ram_here+1, r18
    jmp RESET_DICTIONARY_READY

 ; Even trampoline slots enter a definition; X points to its parameter field.
RAM_SLOT_GATE:
    movw XL, ZL
    ld ZL, X+
    ld ZH, X+
    ijmp

RAM_DOCON:
    ld r24, X+
    ld r25, X
    rjmp PUSH_CELL_NEXT
RAM_DOVAR:
    movw r24, XL
; Shared Forth-only result continuation. Y is the next free stack byte.
PUSH_CELL_NEXT:
    cpi YH, high(data_stack+256)
    brlo DEFINITION_HAS_ROOM
    jmp WORD_OVERFLOW_NEXT
DEFINITION_HAS_ROOM:
    st Y+, r24
    st Y+, r25
    rjmp NEXT

; Enter a RAM colon definition. X is its parameter field address.
RAM_DOCOL:
    mov temp, FRP_L
    cpi temp, 0xFE
    brlo RAM_DOCOL_OK
RAM_DOCOL_OVERFLOW:
    jmp RETURN_OVERFLOW_NEXT
RAM_DOCOL_OK:
    movw ZL, XL
    movw XL, FRP_L
    st X+, r2
    st X+, r3
    movw FRP_L, XL
    ; Z is the first RAM token cell. Enter directly, without NEXT.
RAM_FETCH_TOKEN:
    movw XL, ZL
    movw r24, ZL
    lsl r24
    rol r25
    adiw r24, 6
    ld r18, X+
    ld r19, X
    rjmp RAM_FETCH_COMMON

RAM_NEXT_HANDLER:
    ; NEXT has advanced IP to 2*cell+4. Decode to cell+2.
    movw XL, r2
    lsr XH
    ror XL
    ; Fetch backwards from the end of the cell.
    ld r19, -X
    ld r18, -X
    ; Next odd slot is two bytes beyond the already advanced IP.
    movw r24, r2
    adiw r24, 2
RAM_FETCH_COMMON:
    movw r2, r24
    ldi r16, 1
    mov INLINE_OFFSET, r16
    movw ZL, r18
    ijmp

RuntimeName "LIT"
LIT_RUNTIME:
    ; Computed selector consumes the trampoline's transient inline offset.
    ; Fetch and advance IP before checking stack capacity, even on overflow.
    ldi ZL, low(INLINE_READ_SELECT)
    ldi ZH, high(INLINE_READ_SELECT)
    add ZL, INLINE_OFFSET
    adc ZH, ZERO
    ijmp
INLINE_READ_SELECT:
    rjmp INLINE_READ_FLASH
    rjmp INLINE_READ_RAM
INLINE_READ_FLASH:
    movw ZL, r2
    lpm r24, Z+
    lpm r25, Z+
    movw r2, ZL
    rjmp INLINE_READ_DONE
INLINE_READ_RAM:
    movw XL, r2
    lsr XH
    ror XL
    andi XL, 0xFE
    ld r24, X+
    ld r25, X
    movw ZL, r2
    adiw ZL, 4
    movw r2, ZL
INLINE_READ_DONE:
    ; NEXT clears INLINE_OFFSET on both success and overflow paths.
    cpi YH, high(data_stack+256)
    brlo LIT_HAS_ROOM
    jmp WORD_OVERFLOW_NEXT
LIT_HAS_ROOM:
    st Y+, r24
    st Y+, r25
    rjmp NEXT

EXIT_RUNTIME:
    ; Reject EXIT with an empty software return stack before reading it.
    movw r26, FRP_L
    cpi XH, high(return_stack)
    brne EXIT_HAVE_FRAME
    cpi XL, 2
    brsh EXIT_HAVE_FRAME
    jmp RETURN_UNDERFLOW_NEXT
EXIT_HAVE_FRAME:
    ; Restore caller's byte-addressed IP (no hardware return to discard).
    ld r19, -X
    ld r18, -X
    movw FRP_L, r26
    movw r2, r18
    rjmp NEXT

 ; Debug Forth return stack, bottom to top, unsigned cells.
; r10:r11 traversal pointer survives OUT_UNSIGNED and radio output.
DUMP_RETURN_STACK:
    ldi char, '['
    ldi ZL, low(RSD_INIT)
    ldi ZH, high(RSD_INIT)
    jmp RADIO_CHAR_CONT
RSD_INIT:
    ldi r16, low(return_stack)
    mov r10, r16
    ldi r16, high(return_stack)
    mov r11, r16
RSD_LOOP:
    cp r10, FRP_L
    cpc r11, FRP_H
    breq RSD_END
    ldi char, ' '
    ldi ZL, low(RSD_CELL)
    ldi ZH, high(RSD_CELL)
    jmp RADIO_CHAR_CONT
RSD_CELL:
    movw ZL, r10
    ld r24, Z+
    ld r25, Z+
    movw r10, ZL
    ldi r16, low(RSD_LOOP)
    mov r8, r16
    ldi r16, high(RSD_LOOP)
    mov r9, r16
    jmp OUT_UNSIGNED
RSD_END:
    ldi char, ' '
    ldi ZL, low(RSD_CLOSE)
    ldi ZH, high(RSD_CLOSE)
    jmp RADIO_CHAR_CONT
RSD_CLOSE:
    ldi char, ']'
    ldi ZL, low(OUT_CR)
    ldi ZH, high(OUT_CR)
    jmp RADIO_CHAR_CONT

; Flash dictionary with linked headers. Each header stores a Flash
; WORD address link, followed by length/name. Code follows immediately.
; FIND_WORD returns the Flash word address of the first instruction.
; The assembler-time Link symbol points to the latest header.
; Search RAM headers first, then fall back to the unchanged Flash chain.
; On success r25:r24 is always a Flash WORD XT, C=0.
; Entry: r21:r20 = continuation WORD address. Clobbers r22.
; FIND_WORD searches RAM then Flash; FIND_RAM_WORD searches RAM only.
; Both return XT in r25:r24, carry clear on success, set on miss.
FIND_WORD:
    ldi r22, 1
    rjmp RAM_FIND_START
FIND_RAM_WORD:
    clr r22
RAM_FIND_START:
    lds r24, ram_latest
    lds r25, ram_latest+1
RAM_FIND_ENTRY:
    mov r19, r24
    or r19, r25
    breq RAM_FIND_MISS
    movw XL, r24
    ld r14, X+            ; previous RAM header, low
    ld r15, X+            ; previous RAM header, high
    ld r16, X+            ; name length
    lds r19, token_len
    cp r16, r19
    brne RAM_FIND_NEXT
    ldi ZL, low(token)
    ldi ZH, high(token)
    mov r17, r16
RAM_FIND_COMPARE:
    ld r18, Z+
    ld r19, X+
    cp r18, r19
    brne RAM_FIND_NEXT
    dec r17
    brne RAM_FIND_COMPARE
    ; X now points just after name. Even-length names have padding.
    sbrs r16, 0
    adiw XL, 1
    ld r24, X+            ; trampoline XT low
    ld r25, X             ; trampoline XT high
    clc
    rjmp FIND_RETURN
RAM_FIND_NEXT:
    movw r24, r14
    rjmp RAM_FIND_ENTRY
RAM_FIND_MISS:
    tst r22
    brne FIND_FLASH_WORD
    sec
    rjmp FIND_RETURN

FIND_FLASH_WORD:
    ldi r24, low(FLASH_LAST_HEADER)
    ldi r25, high(FLASH_LAST_HEADER)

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
    rjmp FIND_RETURN

FIND_NEXT:
    ; Follow previous dictionary link
    movw r24, r14

    mov r19, r24
    or r19, r25
    brne FIND_ENTRY

    ; Not found
    sec
FIND_RETURN:
    movw ZL, r20
    ijmp

; Forth-only continuations: preserve callable helper RET conventions.
WORD_UNDERFLOW_NEXT:
    ldi ZL, low(MSG_UNDER*2)
    ldi ZH, high(MSG_UNDER*2)
    rjmp ERROR_PRINT_NEXT
WORD_OVERFLOW_NEXT:
    ldi ZL, low(MSG_OVER*2)
    ldi ZH, high(MSG_OVER*2)
    rjmp ERROR_PRINT_NEXT
RETURN_UNDERFLOW_NEXT:
    ldi ZL, low(MSG_RETURN_UNDER*2)
    ldi ZH, high(MSG_RETURN_UNDER*2)
    rjmp ERROR_PRINT_NEXT
RETURN_OVERFLOW_NEXT:
    ldi ZL, low(MSG_RETURN_OVER*2)
    ldi ZH, high(MSG_RETURN_OVER*2)
    rjmp ERROR_PRINT_NEXT
DICT_FULL_NEXT:
    ldi ZL, low(MSG_DICT_FULL*2)
    ldi ZH, high(MSG_DICT_FULL*2)
    rjmp ERROR_PRINT_NEXT
DIV_ZERO_NEXT:
    ldi ZL, low(MSG_DIV_ZERO*2)
    ldi ZH, high(MSG_DIV_ZERO*2)
    rjmp ERROR_PRINT_NEXT
ARITH_OVERFLOW_NEXT:
    ldi ZL, low(MSG_ARITH_OVER*2)
    ldi ZH, high(MSG_ARITH_OVER*2)
    rjmp ERROR_PRINT_NEXT
ALLOT_INVALID_NEXT:
    ldi ZL, low(MSG_ALLOT_INVALID*2)
    ldi ZH, high(MSG_ALLOT_INVALID*2)
    rjmp ERROR_PRINT_NEXT
ERROR_PRINT_NEXT:
    ldi r24, low(NEXT)
    ldi r25, high(NEXT)
    jmp RADIO_ERROR_BURST
; GPIO port identifiers: 0=A, 1=B, 2=C, 3=D, 4=E, 5=F.
; GPIO_GET_PIN consumes (port bit --); r20 selects PORT offset or read.
; Dispatches NEXT directly. All GPIO words
; reject radio pins PA1/PE0..PE3 and OLED PA2/PA3/PF2/PF3.
GPIO_GET_PIN:
    ; Require two cells before changing Y. Consume both before validation.
    ldi r16, high(data_stack+4)
    cpi YL, low(data_stack+4)
    cpc YH, r16
    brlo GPIO_GET_FAIL_EARLY
    ld r18, -Y                 ; pin high
    ld r19, -Y                 ; pin low
    ld r25, -Y                 ; port high
    ld r24, -Y                 ; port low
    or r18, r25
    brne GPIO_GET_FAIL_EARLY
    cpi r19, 8
    brsh GPIO_GET_FAIL_EARLY
    cpi r24, 6
    brlo GPIO_BIT_VALID
GPIO_GET_FAIL_EARLY:
    rjmp GPIO_GET_FAIL
GPIO_BIT_VALID:
    ; PA1 and PE0..PE3 are reserved for the radio.
    tst r24
    brne GPIO_CHECK_E
    cpi r19, 0
    breq GPIO_GET_FAIL
    cpi r19, 1
    breq GPIO_GET_FAIL
    cpi r19, 2
    breq GPIO_GET_FAIL
    cpi r19, 3
    breq GPIO_GET_FAIL
GPIO_CHECK_E:
    ; PB0/D9 reserved for hardware servo output.
    cpi r24, 1
    brne GPIO_CHECK_RADIO_E
    tst r19
    breq GPIO_GET_FAIL
GPIO_CHECK_RADIO_E:
    cpi r24, 4
    brne GPIO_CHECK_F
    cpi r19, 4
    brlo GPIO_GET_FAIL
GPIO_CHECK_F:
    cpi r24, 5
    brne GPIO_PIN_OK
    cpi r19, 2
    breq GPIO_GET_FAIL
    cpi r19, 3
    breq GPIO_GET_FAIL
GPIO_PIN_OK:
    ; PORTx base = 0x0400 + port*0x20, for A..F.
    lsl r24
    lsl r24
    lsl r24
    lsl r24
    lsl r24
    mov XL, r24
    ldi XH, 0x04
    ldi r18, 1
GPIO_MASK_LOOP:
    tst r19
    breq GPIO_GET_OK
    lsl r18
    dec r19
    rjmp GPIO_MASK_LOOP
GPIO_GET_OK:
    tst r20
    breq GPIO_READ_RESULT
    cpi r20, 8
    breq GPIO_READ_INPUT
    add XL, r20
    st X, r18
    jmp NEXT
GPIO_READ_INPUT:
    adiw XL, 8
GPIO_READ_RESULT:
    ld r19, X
    and r19, r18
    clr r24
    clr r25
    tst r19
    breq GPIO_READ_PUSH
    com r24
    com r25
GPIO_READ_PUSH:
    jmp PUSH_CELL_NEXT
GPIO_GET_FAIL:
    ldi ZL, low(MSG_UNKNOWN*2)
    ldi ZH, high(MSG_UNKNOWN*2)
    jmp ERROR_PRINT_NEXT

 ; RTC free-running at nominal 1024 Hz (32.768 kHz / 32).
; Remaining time in units of 1/128 ms: r12:r11:r10.
; Each RTC tick consumes 125 units. Radio service preserves r8-r15.
; Last RTC sample r15:r14; elapsed ticks r9:r8 (modulo 65536).
GPIO_MS:
    ldi r16, high(data_stack)
    cpi YL, low(data_stack)
    cpc YH, r16
    brne GPIO_MS_ARG
    jmp WORD_UNDERFLOW_NEXT
GPIO_MS_ARG:
    call RADIO_OUTPUT_FLUSH
    ld r11, -Y
    ld r10, -Y
    mov r18, r10
    or r18, r11
    breq GPIO_MS_DONE
    clr r12
    ldi r16, 7
GPIO_MS_SCALE:
    lsl r10
    rol r11
    rol r12
    dec r16
    brne GPIO_MS_SCALE
    lds r14, RTC_CNT
    lds r15, RTC_CNT+1
GPIO_MS_LOOP:
    lds r24, RTC_CNT
    lds r25, RTC_CNT+1
    movw r8, r24
    sub r8, r14
    sbc r9, r15
    mov r18, r8
    or r18, r9
    breq GPIO_MS_LOOP
    movw r14, r24
GPIO_MS_TICK:
    ldi r16, 125
    sub r10, r16
    sbc r11, ZERO
    sbc r12, ZERO
    brcs GPIO_MS_DONE
    mov r18, r10
    or r18, r11
    or r18, r12
    breq GPIO_MS_DONE
    ldi r16, 1
    sub r8, r16
    sbc r9, ZERO
    mov r18, r8
    or r18, r9
    brne GPIO_MS_TICK
    jmp RADIO_MS_POLL
GPIO_MS_RESUME:
    rjmp GPIO_MS_LOOP
GPIO_MS_DONE:
    jmp NEXT

 ; WORDS: newest RAM definitions, then newest Flash definitions.
; r10:r11 previous header; X name byte pointer; r17 remaining length.
; RADIO_CHAR_CONT preserves all three. Neither Forth stack is modified.
LIST_DICTIONARY_WORDS:
    lds r10, ram_latest
    lds r11, ram_latest+1
LDW_RAM_NEXT:
    mov r16, r10
    or r16, r11
    breq LDW_FLASH_START
    movw XL, r10
    ld r10, X+
    ld r11, X+
    ld r17, X+
LDW_RAM_CHAR:
    tst r17
    breq LDW_RAM_END_NAME
    ld char, X+
    dec r17
    ldi ZL, low(LDW_RAM_CHAR)
    ldi ZH, high(LDW_RAM_CHAR)
    jmp RADIO_CHAR_CONT
LDW_RAM_END_NAME:
    ldi char, ' '
    ldi ZL, low(LDW_RAM_NEXT)
    ldi ZH, high(LDW_RAM_NEXT)
    jmp RADIO_CHAR_CONT
LDW_FLASH_START:
    ldi r16, low(FLASH_LAST_HEADER)
    mov r10, r16
    ldi r16, high(FLASH_LAST_HEADER)
    mov r11, r16
LDW_FLASH_NEXT:
    mov r16, r10
    or r16, r11
    breq LDW_DONE
    movw ZL, r10
    lsl ZL
    rol ZH
    lpm r10, Z+
    lpm r11, Z+
    lpm r17, Z+
    movw XL, ZL
LDW_FLASH_CHAR:
    tst r17
    breq LDW_FLASH_END_NAME
    movw ZL, XL
    lpm char, Z+
    movw XL, ZL
    dec r17
    ldi ZL, low(LDW_FLASH_CHAR)
    ldi ZH, high(LDW_FLASH_CHAR)
    jmp RADIO_CHAR_CONT
LDW_FLASH_END_NAME:
    ldi char, ' '
    ldi ZL, low(LDW_FLASH_NEXT)
    ldi ZH, high(LDW_FLASH_NEXT)
    jmp RADIO_CHAR_CONT
LDW_DONE:
    jmp OUT_CR
