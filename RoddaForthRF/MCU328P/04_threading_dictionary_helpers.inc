; ------------------------------------------------------------
; Threaded execution engine
;
; IP is held in r3:r2 (Flash byte address).
; NEXT fetches word-address XTs from Flash at byte-address IP.
; XTs dispatch by IJMP; Forth primitives continue via NEXT.
; Hardware CALL/RET is retained only for assembler helper routines.
; DOCOL/EXIT use the software Forth return stack.
; The ATmega4809 uses a 2-byte hardware return address.
; ------------------------------------------------------------
RUN_XT:
    ; Called with XT (Flash word address) in r25:r24.
    ; Zero IP marks the return to the outer interpreter.
    clr r18
    clr r19
    movw r2, r18
    movw ZL, r24
    ijmp                    ; NEXT_DONE returns to RUN_XT's caller

NEXT:
    movw r24, r2
    mov r18, r24
    or r18, r25
    breq NEXT_DONE
    ; Mirrored thread IP is a Flash BYTE address.
    ; The 512-byte dictionary occupies IP 0x6000..0x63FF.
    mov r18, r25
    andi r18, 0xF0
    cpi r18, 0x60
    brne NEXT_FLASH
    ; Convert Flash BYTE IP to WORD address, execute its RJMP.
    movw ZL, r24
    lsr ZH
    ror ZL
    ijmp
NEXT_FLASH:
    movw ZL, r24
    lpm r18, Z+
    lpm r19, Z+
    movw r2, ZL
    movw ZL, r18
    ijmp
NEXT_DONE:
    ret                    ; return from RUN_XT to outer interpreter

DOCOL:
    ; Reserve two bytes; FRP offset FE is the last valid starting position.
    mov temp, FRP_L
    cpi temp, 0xFE
    brlo DOCOL_OK
DOCOL_OVERFLOW:
    jmp WORD_OVERFLOW_NEXT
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

 ; Unified RAM dictionary allocator: header directly precedes entry marker/body.
; RAM_CREATE: token/token_len supply name; XT is computed as end of header.
; Appends link, length, name, alignment padding and XT into 0x3000..0x37FF.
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
    movw r20, XL
    add r20, r19
    ldi r18, 0
    adc r21, r18
    ; Leave four bytes for marker and minimum EXIT cell.
    ; Header end must be <= 0x37FC.
    ldi r22, high(RAM_DICT_END - 4)
    cp r21, r22
    brlo RC_ROOM
    brne RC_FULL
    ldi r22, low(RAM_DICT_END - 4)
    cp r20, r22
    breq RC_ROOM
    brsh RC_FULL
RC_ROOM:
    ; Entry XT is the marker address immediately after this header.
    ; On ATmega328P, RAM dictionary bytes 0x0600..0x07FF execute
    ; through Flash WORD trampoline slots 0x3000..0x31FF.
    ; Keep r20:r21 as the SRAM end; only translate the stored XT.
    movw r24, r20
.if TARGET_MCU == 328
    subi r24, low(-RAM_XT_OFFSET)
    sbci r25, high(-RAM_XT_OFFSET)
.endif
    ; Preserve new end and XT across the copy.
    push r20
    push r21
    push r24
    push r25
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
    pop r25
    pop r24
    st X+, r24
    st X+, r25
    pop r21
    pop r20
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
    ret
RC_FULL:
    sec
    ret

 ; RAM_COMPILE_XT appends a 16-bit cell in the unified SRAM dictionary.
; C=1 if no space. The upper exclusive bound is 0x3800.
RAM_COMPILE_XT:
    lds XL, ram_thread_here
    lds XH, ram_thread_here+1
    cpi XH, high(RAM_DICT_END)
    brsh RCT_FULL
    cpi XH, RAM_DICT_LAST_PAGE
    brne RCT_STORE
    cpi XL, 0xFF
    brsh RCT_FULL
RCT_STORE:
    st X+, r24
    st X+, r25
    sts ram_thread_here, XL
    sts ram_thread_here+1, XH
    sts ram_here, XL
    sts ram_here+1, XH
    clc
    ret
RCT_FULL:
    sec
    ret

; Initialise dictionary and create the original DOUBLE through allocator.
INIT_RAM_DICTIONARY:
    clr r18
    sts ram_latest, r18
    sts ram_latest+1, r18
    sts compile_mode, r18
    sts ram_next_slot, r18
    ldi r18, low(RAM_DICT_BASE)
    sts ram_thread_here, r18
    ldi r18, high(RAM_DICT_BASE)
    sts ram_thread_here+1, r18
    ldi r18, low(RAM_DICT_BASE)
    sts ram_here, r18
    ldi r18, high(RAM_DICT_BASE)
    sts ram_here+1, r18
    ; Install startup DOUBLE in slot 0, using the same compiler path.
    ldi ZL, low(RAM_BOOT_NAME*2)
    ldi ZH, high(RAM_BOOT_NAME*2)
    ldi XL, low(token)
    ldi XH, high(token)
    ldi r17, 6
    sts token_len, r17
RID_NAME:
    lpm r18, Z+
    st X+, r18
    dec r17
    brne RID_NAME
    ldi r18, 2
    sts compile_mode, r18
    rcall BEGIN_COLON
    ldi r24, low(DUP_XT)
    ldi r25, high(DUP_XT)
    rcall RAM_COMPILE_XT
    ldi r24, low(XT_PLUS)
    ldi r25, high(XT_PLUS)
    rcall RAM_COMPILE_XT
    ldi r24, low(XT_EXIT)
    ldi r25, high(XT_EXIT)
    rcall RAM_COMPILE_XT
    clr r18
    sts compile_mode, r18
    ret

RAM_BOOT_NAME:
    .db "DOUBLE"

 ; Both entry and body Flash slots jump here. An entry slot contains
; 0xFFFF in SRAM; ordinary threaded cells contain a valid XT.
RAM_SLOT_GATE:
.if TARGET_MCU == 328
    ; Z is the Flash WORD XT, not an SRAM pointer.
    ; Subtract RAM_XT_OFFSET to recover SRAM byte address.
    subi ZL, low(RAM_XT_OFFSET)
    sbci ZH, high(RAM_XT_OFFSET)
.endif
    movw XL, ZL
    ld r18, X+
    ld r19, X
    ; Both entry markers have high byte 0xFF.
    ; 0xFFFF = colon definition, 0xFFFE = CREATE word.
    cpi r19, 0xFF
    brne RAM_SLOT_FETCH
    cpi r18, 0xFF
    breq RAM_DOCOL
    cpi r18, 0xFE
    breq RAM_DOVAR
    cpi r18, 0xFD
    breq RAM_DOCON
    rjmp RAM_SLOT_FETCH
RAM_DOCON:
    ; Push inline 16-bit constant without changing the dictionary.
    movw XL, ZL
    adiw XL, 2
    ld r24, X+
    ld r25, X
    jmp PUSH_CELL_NEXT
RAM_DOVAR:
    ; Data field starts immediately after the two-byte marker.
    movw r24, ZL
    adiw r24, 2
    jmp PUSH_CELL_NEXT
RAM_SLOT_FETCH:
    jmp RAM_FETCH_TOKEN

; Enter a RAM colon definition. Z is its trampoline XT.
RAM_DOCOL:
    ; Reserve two bytes; FRP offset FE is the last valid starting position.
    mov temp, FRP_L
    cpi temp, 0xFE
    brlo RAM_DOCOL_OK
RAM_DOCOL_OVERFLOW:
    jmp WORD_OVERFLOW_NEXT
RAM_DOCOL_OK:
    movw XL, FRP_L
    st X+, r2
    st X+, r3
    movw FRP_L, XL
    ; Body begins immediately after the two-byte entry marker.
    adiw ZL, 2
.if TARGET_MCU == 328
    subi ZL, low(-RAM_XT_OFFSET)
    sbci ZH, high(-RAM_XT_OFFSET)
.endif
    lsl ZL
    rol ZH
    movw r2, ZL
    rjmp NEXT

RAM_FETCH_TOKEN:
    movw XL, ZL
    ld r18, X+
    ld r19, X
    ; Advance to next even Flash WORD slot: +2 words = +4 bytes.
    movw r24, r2
    adiw r24, 4
    movw r2, r24
    movw ZL, r18
    ijmp

RuntimeName "LIT"
LIT_RUNTIME:
    ; r3:r2 is the byte-addressed IP. Mirrored RAM threads occupy
    ; Flash byte addresses 0x6000..0x6FFF; all others are real Flash.
    ; Preserve the existing SRAM path exactly for regression safety.
    mov r18, r3
    andi r18, 0xF0
    cpi r18, 0x60
    breq LIT_RAM
LIT_FLASH:
    ; Fetch inline 16-bit literal directly from program memory.
    movw ZL, r2
    lpm r24, Z+
    lpm r25, Z+
    movw r2, ZL               ; Flash thread advances by two bytes
    call PUSH_CELL
    jmp NEXT
LIT_RAM:
    ; IP is the Flash BYTE address of the next mirrored RAM slot.
    movw r24, r2
    lsr r25
    ror r24
    ; For 328, Flash word slot minus offset gives SRAM byte address.
.if TARGET_MCU == 328
    subi r24, low(RAM_XT_OFFSET)
    sbci r25, high(RAM_XT_OFFSET)
.endif
    movw XL, r24
    ld r24, X+
    ld r25, X
    ; Preserve literal across updating IP.
    push r24
    push r25
    movw r24, r2
    adiw r24, 4
    movw r2, r24
    pop r25
    pop r24
    call PUSH_CELL
    jmp NEXT

EXIT_RUNTIME:
    ; Restore caller's byte-addressed IP (no hardware return to discard).
    movw r26, FRP_L
    sbiw r26, 2
    ld r18, X+
    ld r19, X+
    sbiw r26, 2
    movw FRP_L, r26
    movw r2, r18
    rjmp NEXT

; Debug Forth return stack without modifying it.
; Prints each saved IP as an unsigned decimal Flash BYTE address.
DUMP_RETURN_STACK:
    ldi char, '['
    call SEND_CHAR
    movw r10, FRP_L
    ; Walk from bottom of return stack upwards.
    ldi r16, low(return_stack)
    mov r8, r16
    ldi r16, high(return_stack)
    mov r9, r16
RSD_LOOP:
    cp r8, r10
    cpc r9, r11
    breq RSD_END
    ldi char, ' '
    call SEND_CHAR
    movw ZL, r8
    ld r24, Z+
    ld r25, Z+
    movw r8, ZL
    call PRINT_U16
    rjmp RSD_LOOP
RSD_END:
    ldi char, ' '
    call SEND_CHAR
    ldi char, ']'
    call SEND_CHAR
    ldi char, 13
    call SEND_CHAR
    ldi char, 10
    call SEND_CHAR
    ret



; Flash dictionary with linked headers. Each header stores a Flash
; WORD address link, followed by length/name. Code follows immediately.
; FIND_WORD returns the Flash word address of the first instruction.
; The assembler-time Link symbol points to the latest header.
; Search RAM headers first, then fall back to the unchanged Flash chain.
; On success r25:r24 is always a Flash WORD XT, C=0.
FIND_WORD:
    rcall FIND_RAM_WORD
    brcc FIND_WORD_FOUND
    rjmp FIND_FLASH_WORD
FIND_WORD_FOUND:
    ret

FIND_RAM_WORD:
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
    ret
RAM_FIND_NEXT:
    movw r24, r14
    rjmp RAM_FIND_ENTRY
RAM_FIND_MISS:
    sec
    ret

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

; Forth-only continuations: preserve callable helper RET conventions.
PUSH_CELL_NEXT:
    call PUSH_CELL
    jmp NEXT
WORD_UNDERFLOW_NEXT:
    call WORD_UNDERFLOW
    jmp NEXT
WORD_OVERFLOW_NEXT:
    call WORD_OVERFLOW
    jmp NEXT
DUMP_RETURN_STACK_NEXT:
    call DUMP_RETURN_STACK
    jmp NEXT

; GPIO port identifiers: 0=A, 1=B, 2=C, 3=D, 4=E, 5=F.
; GPIO_GET_PIN consumes (port bit --), returns mask in r18 and PORT base
; address in X. Carry indicates invalid or protected pin. All GPIO words
; reject radio pins PA1 and PE0..PE3 (including reads, for consistency).
; ATmega328P GPIO backend: port numbers 1=B, 2=C, 3=D.
; Port A/E/F do not exist. Radio pins PB0, PB3..PB5, PD7 and
; IRQ PD2 are protected. X points to PINx (data-memory address).
; r18 = bit mask. GPIO_WRITE receives operation in r20.
.if TARGET_MCU == 328
GPIO_GET_PIN:
    call POP_CELL
    brcs GPIO_GET_FAIL_328
    tst r25
    brne GPIO_GET_FAIL_328
    cpi r24, 8
    brsh GPIO_GET_FAIL_328
    mov r19, r24
    call POP_CELL
    brcs GPIO_GET_FAIL_328
    tst r25
    brne GPIO_GET_FAIL_328
    cpi r24, 1
    breq GPIO_PORT_B_328
    cpi r24, 2
    breq GPIO_PORT_C_328
    cpi r24, 3
    breq GPIO_PORT_D_328
    rjmp GPIO_GET_FAIL_328
GPIO_PORT_B_328:
    cpi r19, 0
    breq GPIO_GET_FAIL_328
    cpi r19, 3
    brsh GPIO_GET_FAIL_328
    ldi XL, 0x23               ; PINB data-space address
    rjmp GPIO_MASK_328
GPIO_PORT_C_328:
    cpi r19, 7                 ; PC7 unavailable
    breq GPIO_GET_FAIL_328
    ldi XL, 0x26               ; PINC
    rjmp GPIO_MASK_328
GPIO_PORT_D_328:
    cpi r19, 2                 ; nRF24 IRQ
    breq GPIO_GET_FAIL_328
    cpi r19, 7                 ; nRF24 CE
    breq GPIO_GET_FAIL_328
    ldi XL, 0x29               ; PIND
GPIO_MASK_328:
    clr XH
    ldi r18, 1
GPIO_MASK_LOOP_328:
    tst r19
    breq GPIO_GET_OK_328
    lsl r18
    dec r19
    rjmp GPIO_MASK_LOOP_328
GPIO_GET_OK_328:
    clc
    ret
GPIO_GET_FAIL_328:
    sec
    ret

; PINx + 1 = DDRx, PINx + 2 = PORTx.
; Write uses read/modify/write; no interrupt-driven GPIO updates yet.
GPIO_WRITE:
    call GPIO_GET_PIN
    brcs GPIO_WRITE_BAD_328
    cpi r20, 1
    breq GPIO_DIR_SET_328
    cpi r20, 2
    breq GPIO_DIR_CLR_328
    adiw XL, 2
    ld r19, X
    cpi r20, 5
    breq GPIO_OUT_SET_328
    cpi r20, 6
    breq GPIO_OUT_CLR_328
    cpi r20, 7
    breq GPIO_OUT_TOGGLE_328
    rjmp GPIO_WRITE_BAD_328
GPIO_DIR_SET_328:
    adiw XL, 1
    ld r19, X
    or r19, r18
    st X, r19
    rjmp GPIO_WRITE_OK_328
GPIO_DIR_CLR_328:
    adiw XL, 1
    ld r19, X
    com r18
    and r19, r18
    st X, r19
    rjmp GPIO_WRITE_OK_328
GPIO_OUT_SET_328:
    or r19, r18
    st X, r19
    rjmp GPIO_WRITE_OK_328
GPIO_OUT_CLR_328:
    com r18
    and r19, r18
    st X, r19
    rjmp GPIO_WRITE_OK_328
GPIO_OUT_TOGGLE_328:
    eor r19, r18
    st X, r19
GPIO_WRITE_OK_328:
    clc
    ret
GPIO_WRITE_BAD_328:
    sec
    ret
.else
GPIO_GET_PIN:
    call POP_CELL                 ; bit
    brcs GPIO_GET_FAIL
    tst r25
    brne GPIO_GET_FAIL
    cpi r24, 8
    brsh GPIO_GET_FAIL
    mov r19, r24                 ; bit index
    call POP_CELL                 ; port
    brcs GPIO_GET_FAIL
    tst r25
    brne GPIO_GET_FAIL
    cpi r24, 6
    brsh GPIO_GET_FAIL
    ; PA1 and PE0..PE3 are reserved for the radio.
    tst r24
    brne GPIO_CHECK_E
    cpi r19, 1
    breq GPIO_GET_FAIL
GPIO_CHECK_E:
    cpi r24, 4
    brne GPIO_PIN_OK
    cpi r19, 4
    brlo GPIO_GET_FAIL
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
    clc
    ret
GPIO_GET_FAIL:
    sec
    ret

 ; Common GPIO setter, r20 = PORT register offset:
; DIRSET=1, DIRCLR=2, OUTSET=5, OUTCLR=6, OUTTGL=7.
; Returns carry set on invalid/protected pin; never dispatches NEXT.
GPIO_WRITE:
    call GPIO_GET_PIN
    brcs GPIO_WRITE_BAD
    add XL, r20
    st X, r18
    clc
    ret
GPIO_WRITE_BAD:
    sec
    ret

.endif

GPIO_INVALID:
    ; Diagnostic helper: returns normally to its Forth primitive.
    ldi ZL, low(MSG_UNKNOWN*2)
    ldi ZH, high(MSG_UNKNOWN*2)
    call PRINT_FLASH
    ret

; Delay one millisecond at a time, polling radio RX.
; Returns carry set on stack underflow, clear on success.
GPIO_MS:
    call POP_CELL
    brcs GPIO_MS_UNDER
    movw r10, r24
GPIO_MS_LOOP:
    mov r18, r10
    or r18, r11
    breq GPIO_MS_DONE
    ldi ticks, 1
    call DELAY_MS
    call RADIO_RX_SERVICE
    ldi r24, 1
    sub r10, r24
    clr r24
    sbc r11, r24
    rjmp GPIO_MS_LOOP
GPIO_MS_DONE:
    clc
    ret
GPIO_MS_UNDER:
    sec
    ret

; WORDS: list newest RAM definitions, then newest Flash definitions.
; Uses hardware stack for traversal state; never touches the Forth stacks.
LIST_DICTIONARY_WORDS:
    lds r24, ram_latest
    lds r25, ram_latest+1
LDW_RAM_NEXT:
    mov r16, r24
    or r16, r25
    breq LDW_FLASH_START
    movw XL, r24
    ld r18, X+                  ; previous link
    ld r19, X+
    ld r17, X+                  ; length
    push r18
    push r19
LDW_RAM_CHAR:
    tst r17
    breq LDW_RAM_END_NAME
    ld char, X+
    push XL
    push XH
    push r17
    call SEND_CHAR
    pop r17
    pop XH
    pop XL
    dec r17
    rjmp LDW_RAM_CHAR
LDW_RAM_END_NAME:
    ldi char, ' '
    call SEND_CHAR
    pop r25
    pop r24
    rjmp LDW_RAM_NEXT
LDW_FLASH_START:
    ldi r24, low(FLASH_LAST_HEADER)
    ldi r25, high(FLASH_LAST_HEADER)
LDW_FLASH_NEXT:
    mov r16, r24
    or r16, r25
    breq LDW_DONE
    movw ZL, r24
    lsl ZL
    rol ZH
    lpm r18, Z+                 ; previous Flash word-address link
    lpm r19, Z+
    lpm r17, Z+                 ; length
    push r18
    push r19
LDW_FLASH_CHAR:
    tst r17
    breq LDW_FLASH_END_NAME
    lpm char, Z+
    push ZL
    push ZH
    push r17
    call SEND_CHAR
    pop r17
    pop ZH
    pop ZL
    dec r17
    rjmp LDW_FLASH_CHAR
LDW_FLASH_END_NAME:
    ldi char, ' '
    call SEND_CHAR
    pop r25
    pop r24
    rjmp LDW_FLASH_NEXT
LDW_DONE:
    ldi char, 13
    call SEND_CHAR
    ldi char, 10
    call SEND_CHAR
    ret


; v0.8q: boundary between runtime/helpers and fixed primitive region.
FLASH_RUNTIME_END:
.if TARGET_MCU == 328
    .if FLASH_RUNTIME_END > FLASH_PRIMITIVES_ORG
        .error "328 runtime exceeds Flash primitive origin"
    .endif
.endif
