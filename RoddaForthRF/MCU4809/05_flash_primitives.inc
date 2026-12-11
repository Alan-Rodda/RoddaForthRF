; Dedicated Flash Forth dictionary (WORD addresses).
.org 0x5000
; Linked Flash dictionary: MakeDef emits metadata immediately before AVR code.
; Links are Flash WORD addresses, 0 terminates the chain.
MakeDef "DUP"
DUP_XT:
    ldi r16, high(data_stack+0)
    cpi YL, low(data_stack+0)
    cpc YH, r16
    brne DUP_NONEMPTY
    jmp WORD_UNDERFLOW_NEXT
DUP_NONEMPTY:
    cpi YH, high(data_stack+256)
    brlo DUP_HAS_ROOM
    jmp WORD_OVERFLOW_NEXT
DUP_HAS_ROOM:
    sbiw r28, 2
    ld r24, Y+
    ld r25, Y+
    st Y+, r24
    st Y+, r25
    jmp NEXT

MakeDef "DROP"
XT_DROP:
    ldi r16, high(data_stack)
    cpi YL, low(data_stack)
    cpc YH, r16
    brne DROP_HAS_ARG
    jmp WORD_UNDERFLOW_NEXT
DROP_HAS_ARG:
    sbiw r28, 2
    jmp NEXT

; SWAP ( x1 x2 -- x2 x1 )
MakeDef "SWAP"
XT_SWAP:
    ldi r16, high(data_stack+4)
    cpi YL, low(data_stack+4)
    cpc YH, r16
    brsh SWAP_OK
    jmp WORD_UNDERFLOW_NEXT
SWAP_OK:
    ; Exchange the two top cells in place; stack depth and Y unchanged.
    movw r30, r28
    ld r21, -Z
    ld r20, -Z
    ld r19, -Z
    ld r18, -Z
    st Z+, r20
    st Z+, r21
    st Z+, r18
    st Z+, r19
    jmp NEXT

MakeDef "OVER"
XT_OVER:
    ldi r16, high(data_stack+4)
    cpi YL, low(data_stack+4)
    cpc YH, r16
    brsh OVER_DEPTH_OK
    jmp WORD_UNDERFLOW_NEXT
OVER_DEPTH_OK:
    cpi YH, high(data_stack+256)
    brlo OVER_OK
    jmp WORD_OVERFLOW_NEXT
OVER_OK:
    sbiw r28, 4                 ; Y -> x1 (low byte)
    ld r24, Y+
    ld r25, Y+
    adiw r28, 2                 ; Y -> next free
    st Y+, r24
    st Y+, r25
    jmp NEXT

; ROT ( x1 x2 x3 -- x2 x3 x1 )
MakeDef "ROT"
XT_ROT:
    ldi r16, high(data_stack+6)
    cpi YL, low(data_stack+6)
    cpc YH, r16
    brsh ROT_OK
    jmp WORD_UNDERFLOW_NEXT
ROT_OK:
    movw r30, r28

    ; Read three cells backwards.
    ld r23, -Z
    ld r22, -Z
    ld r21, -Z
    ld r20, -Z
    ld r19, -Z
    ld r18, -Z

    ; Write three cells forwards in rotated order.
    st Z+, r20
    st Z+, r21
    st Z+, r22
    st Z+, r23
    st Z+, r18
    st Z+, r19

    jmp NEXT

MakeDef "NIP"
XT_NIP:
    ldi r16, high(data_stack+4)
    cpi YL, low(data_stack+4)
    cpc YH, r16
    brsh NIP_OK
    jmp WORD_UNDERFLOW_NEXT
NIP_OK:
    ; Replace x1 with x2, then discard the original top cell.
    ld r19, -Y
    ld r18, -Y
    sbiw r28, 2
    st Y+, r18
    st Y+, r19
    jmp NEXT

MakeDef "TUCK"
XT_TUCK:
    ldi r16, high(data_stack+4)
    cpi YL, low(data_stack+4)
    cpc YH, r16
    brsh TUCK_DEPTH_OK
    jmp WORD_UNDERFLOW_NEXT
TUCK_DEPTH_OK:
    cpi YH, high(data_stack+256)
    brlo TUCK_OK
    jmp WORD_OVERFLOW_NEXT
TUCK_OK:
    ; x1 x2 -> x2 x1 x2, using the verified free cell above Y.
    ld r21, -Y
    ld r20, -Y
    ld r19, -Y
    ld r18, -Y
    st Y+, r20
    st Y+, r21
    st Y+, r18
    st Y+, r19
    st Y+, r20
    st Y+, r21
    jmp NEXT

MakeDef "2DUP"
XT_TWO_DUP:
    ldi r16, high(data_stack+4)
    cpi YL, low(data_stack+4)
    cpc YH, r16
    brsh TWO_DUP_DEPTH_OK
    jmp WORD_UNDERFLOW_NEXT
TWO_DUP_DEPTH_OK:
    ldi r16, high(data_stack+254)
    cpi YL, low(data_stack+254)
    cpc YH, r16               ; needs two free cells
    brlo TWO_DUP_OK
    jmp WORD_OVERFLOW_NEXT
TWO_DUP_OK:
    sbiw r28, 4
    ld r12, Y+
    ld r13, Y+
    ld r14, Y+
    ld r15, Y+
    st Y+, r12
    st Y+, r13
    st Y+, r14
    st Y+, r15
    jmp NEXT

MakeDef "+"
XT_PLUS:
    ldi r16, high(data_stack+4)
    cpi YL, low(data_stack+4)
    cpc YH, r16
    brsh PLUS_HAS_ARGS
    jmp WORD_UNDERFLOW_NEXT
PLUS_HAS_ARGS:
    ld r13, -Y
    ld r12, -Y
    ld r25, -Y
    ld r24, -Y
    add r24, r12
    adc r25, r13
    st Y+, r24
    st Y+, r25
    jmp NEXT

; - ( n1 n2 -- n1-n2 ) 16-bit subtraction.
MakeDef "-"
XT_MINUS:
    ldi r16, high(data_stack+4)
    cpi YL, low(data_stack+4)
    cpc YH, r16
    brsh MINUS_HAS_ARGS
    jmp WORD_UNDERFLOW_NEXT
MINUS_HAS_ARGS:
    ld r13, -Y
    ld r12, -Y
    ld r25, -Y
    ld r24, -Y
    sub r24, r12
    sbc r25, r13
    st Y+, r24
    st Y+, r25
    jmp NEXT

; 0= ( n -- flag ) 0xFFFF if zero, else 0.
MakeDef "0="
XT_ZERO_EQUAL:
    ldi r16, high(data_stack+0)
    cpi YL, low(data_stack+0)
    cpc YH, r16
    brne ZERO_EQUAL_HAS_ARG
    jmp WORD_UNDERFLOW_NEXT
ZERO_EQUAL_HAS_ARG:
    ld r25, -Y
    ld r24, -Y
    or r24, r25
    breq COMPARE_TRUE
    rjmp COMPARE_FALSE

; = ( n1 n2 -- flag ) true if cells are identical.
MakeDef "="
XT_EQUAL:
    ldi r16, high(data_stack+4)
    cpi YL, low(data_stack+4)
    cpc YH, r16
    brsh EQUAL_HAS_ARGS
    jmp WORD_UNDERFLOW_NEXT
EQUAL_HAS_ARGS:
    ld r13, -Y
    ld r12, -Y
    ld r25, -Y
    ld r24, -Y
    cp r24, r12
    cpc r25, r13
    breq COMPARE_TRUE
    rjmp COMPARE_FALSE

; < ( n1 n2 -- flag ) signed 16-bit comparison.
; CP/CPC establishes signed S = N xor V, tested by BRLT.
MakeDef "<"
XT_LESS_THAN:
    ldi r16, high(data_stack+4)
    cpi YL, low(data_stack+4)
    cpc YH, r16
    brsh LESS_THAN_HAS_ARGS
    jmp WORD_UNDERFLOW_NEXT
LESS_THAN_HAS_ARGS:
    ld r13, -Y
    ld r12, -Y
    ld r25, -Y
    ld r24, -Y
    cp r24, r12
    cpc r25, r13
    brlt COMPARE_TRUE
COMPARE_FALSE:
    st Y+, ZERO
    st Y+, ZERO
    jmp NEXT
COMPARE_TRUE:
    ldi r24, 0xFF
    st Y+, r24
    st Y+, r24
    jmp NEXT

; . ( n -- ): print and consume one signed 16-bit cell, followed by a space.
MakeDef "."
XT_DOT:
    ldi r16, high(data_stack)
    cpi YL, low(data_stack)
    cpc YH, r16
    brne DOT_HAS_ARG
    jmp WORD_UNDERFLOW_NEXT
DOT_HAS_ARG:
    ld r25, -Y
    ld r24, -Y
    ldi r16, low(DOT_SPACE)
    mov r8, r16
    ldi r16, high(DOT_SPACE)
    mov r9, r16
    jmp OUT_SIGNED
DOT_SPACE:
    ldi char, ' '
    ldi ZL, low(NEXT)
    ldi ZH, high(NEXT)
    jmp RADIO_CHAR_CONT

MakeDef ".S"
    ldi char, '<'
    ldi ZL, low(DOTS_DEPTH)
    ldi ZH, high(DOTS_DEPTH)
    jmp RADIO_CHAR_CONT
DOTS_DEPTH:
    ldi r24, high(data_stack)
    cp r24, YH
    mov r24, YL
    ror r24
    clr r25
    ldi r16, low(DOTS_CLOSE)
    mov r8, r16
    ldi r16, high(DOTS_CLOSE)
    mov r9, r16
    jmp OUT_UNSIGNED
DOTS_CLOSE:
    ldi char, '>'
    ldi ZL, low(DOTS_INIT)
    ldi ZH, high(DOTS_INIT)
    jmp RADIO_CHAR_CONT
DOTS_INIT:
    ldi r16, low(data_stack)
    mov r10, r16
    ldi r16, high(data_stack)
    mov r11, r16
DOTS_LOOP:
    cp r10, YL
    cpc r11, YH
    breq DOTS_DONE
    ldi char, ' '
    ldi ZL, low(DOTS_CELL)
    ldi ZH, high(DOTS_CELL)
    jmp RADIO_CHAR_CONT
DOTS_CELL:
    movw ZL, r10
    ld r24, Z+
    ld r25, Z+
    movw r10, ZL
    ldi r16, low(DOTS_LOOP)
    mov r8, r16
    ldi r16, high(DOTS_LOOP)
    mov r9, r16
    jmp OUT_SIGNED
DOTS_DONE:
    jmp OUT_CR

; Numeric output: r8:r9 final continuation, r12:r13 remainder.
; X points to decimal powers; r17 digit count; r14 digit; r15 leading flag.
OUT_SIGNED:
    sbrs r25, 7
    rjmp OUT_UNSIGNED
    com r24
    com r25
    adiw r24, 1
    movw r12, r24
    ldi char, '-'
    ldi ZL, low(OUT_MAGNITUDE)
    ldi ZH, high(OUT_MAGNITUDE)
    jmp RADIO_CHAR_CONT
OUT_MAGNITUDE:
    movw r24, r12
OUT_UNSIGNED:
    movw r12, r24
    ldi XL, low(DEC_POWERS*2)
    ldi XH, high(DEC_POWERS*2)
    ldi r17, 5
    clr r15
OUT_DIGIT:
    movw ZL, XL
    lpm r20, Z+
    lpm r21, Z+
    movw XL, ZL
    clr r14
OUT_SUB:
    cp r12, r20
    cpc r13, r21
    brlo OUT_DIGIT_READY
    sub r12, r20
    sbc r13, r21
    inc r14
    rjmp OUT_SUB
OUT_DIGIT_READY:
    tst r14
    brne OUT_PRINT_DIGIT
    tst r15
    brne OUT_PRINT_DIGIT
    cpi r17, 1
    brne OUT_SKIP_DIGIT
OUT_PRINT_DIGIT:
    ldi r16, 1
    mov r15, r16
    mov char, r14
    subi char, -48
    ldi ZL, low(OUT_SKIP_DIGIT)
    ldi ZH, high(OUT_SKIP_DIGIT)
    jmp RADIO_CHAR_CONT
OUT_SKIP_DIGIT:
    dec r17
    brne OUT_DIGIT
    movw ZL, r8
    ijmp

OUT_CR:
    ldi char, 13
    ldi ZL, low(OUT_LF)
    ldi ZH, high(OUT_LF)
    jmp RADIO_CHAR_CONT
OUT_LF:
    ldi char, 10
    ldi ZL, low(NEXT)
    ldi ZH, high(NEXT)
    jmp RADIO_CHAR_CONT

; First threaded definition: duplicates the TOP cell twice.
; (A true 2DUP needs OVER OVER, not DUP DUP.)
MakeDef "DUP2"
XT_DUP2:
    jmp DOCOL                 ; two Flash words
    .dw DUP_XT
    .dw DUP_XT
    .dw XT_EXIT

 ; Runtime literal: fetch inline cell from mirrored SRAM and push it.
; Current compiler creates literals only in RAM threads.
 ; Runtime for ." : IP points to a 16-bit length followed by packed
; bytes in the mirrored RAM dictionary. Advance IP before radio output.
    ; RuntimeName for ." (two characters): pad, marker, name, length.
    .db 0, 0xA5, 0x5A, 0x2E, 0x22, 2
XT_DOT_QUOTE:
    ldi ZL, low(DQ_READ_SELECT)
    ldi ZH, high(DQ_READ_SELECT)
    add ZL, INLINE_OFFSET
    adc ZH, ZERO
    clr INLINE_OFFSET
    ijmp
DQ_READ_SELECT:
    rjmp DQ_RUNTIME_FLASH
    rjmp DQ_RUNTIME_RAM

DQ_RUNTIME_FLASH:
    ; Read the inline 16-bit character count from Flash.
    movw ZL, r2
    lpm r14, Z+
    lpm r15, Z+
    ; Z now points to the packed character bytes.
    movw r12, ZL
    ; Move IP beyond the string, including its alignment pad.
    movw r24, r12
    add r24, r14
    adc r25, r15
    sbrc r24, 0
    adiw r24, 1
    movw r2, r24
    ; Output exactly count characters from Flash.
    movw XL, r12
    jmp OUT_FLASH_BYTES

DQ_RUNTIME_RAM:
    movw r24, r2
    lsr r25
    ror r24
    andi r24, 0xFE
    movw XL, r24
    ld r14, X+
    ld r15, X+
    movw r20, r14
    ; Advance IP past length cell and ceil(length/2) data cells.
    movw r24, r2
    adiw r24, 4
DQ_RUNTIME_ADVANCE:
    mov r18, r20
    or r18, r21
    breq DQ_RUNTIME_SEND
    adiw r24, 4
    subi r20, 2
    sbci r21, 0
    brcc DQ_RUNTIME_ADVANCE
    clr r20
    clr r21
DQ_RUNTIME_SEND:
    movw r2, r24
    jmp OUT_RAM_BYTES

 ; Counted runtime output. X pointer and r15:r14 count survive radio.
OUT_FLASH_BYTES:
    mov r18, r14
    or r18, r15
    brne OUT_FLASH_CHAR
    jmp NEXT
OUT_FLASH_CHAR:
    movw ZL, XL
    lpm char, Z+
    movw XL, ZL
    ldi ZL, low(OUT_FLASH_ADVANCE)
    ldi ZH, high(OUT_FLASH_ADVANCE)
    jmp RADIO_CHAR_CONT
OUT_FLASH_ADVANCE:
    ldi r16, 1
    sub r14, r16
    sbc r15, ZERO
    rjmp OUT_FLASH_BYTES
OUT_RAM_BYTES:
    mov r18, r14
    or r18, r15
    brne OUT_RAM_CHAR
    jmp NEXT
OUT_RAM_CHAR:
    ld char, X+
    ldi ZL, low(OUT_RAM_ADVANCE)
    ldi ZH, high(OUT_RAM_ADVANCE)
    jmp RADIO_CHAR_CONT
OUT_RAM_ADVANCE:
    ldi r16, 1
    sub r14, r16
    sbc r15, ZERO
    rjmp OUT_RAM_BYTES

; S" runtime: inline count and packed bytes follow this XT.
; RAM IP is mirrored; Flash IP is a physical byte address.
    ; RuntimeName for S" (two characters): pad, marker, name, length.
    .db 0, 0xA5, 0x5A, 0x53, 0x22, 2
XT_S_QUOTE:
    ldi ZL, low(SQ_READ_SELECT)
    ldi ZH, high(SQ_READ_SELECT)
    add ZL, INLINE_OFFSET
    adc ZH, ZERO
    clr INLINE_OFFSET
    ijmp
SQ_READ_SELECT:
    rjmp SQ_RUNTIME_FLASH
    rjmp SQ_RUNTIME_RAM
SQ_RUNTIME_FLASH:
    movw ZL, r2
    lpm r14, Z+
    lpm r15, Z+
    movw r24, ZL
    add r24, r14
    adc r25, r15
    sbrc r24, 0
    adiw r24, 1
    movw r2, r24
    ; Return data-space mapped Flash address for TYPE and C@.
    subi ZL, low(-FLASH_MAP_BASE)
    sbci ZH, high(-FLASH_MAP_BASE)
    movw r12, ZL
    rjmp SQ_RUNTIME_PUSH
SQ_RUNTIME_RAM:
    movw r24, r2
    lsr r25
    ror r24
    andi r24, 0xFE
    movw XL, r24
    ld r14, X+
    ld r15, X+
    ; X now points to first character; retain address and length.
    movw r12, XL
    movw r20, r14
    movw r24, r2
    adiw r24, 4
SQ_RUNTIME_ADVANCE:
    mov r18, r20
    or r18, r21
    breq SQ_RUNTIME_PUSH
    adiw r24, 4
    subi r20, 2
    sbci r21, 0
    brcc SQ_RUNTIME_ADVANCE
    clr r20
    clr r21
SQ_RUNTIME_PUSH:
    movw r2, r24
    ; Preserve the original sequential push semantics on overflow.
    cpi YH, high(data_stack+256)
    brsh SQ_RUNTIME_OVERFLOW
    st Y+, r12
    st Y+, r13
    cpi YH, high(data_stack+256)
    brsh SQ_RUNTIME_OVERFLOW
    st Y+, r14
    st Y+, r15
    jmp NEXT
SQ_RUNTIME_OVERFLOW:
    jmp WORD_OVERFLOW_NEXT

; EXIT ( -- ) returns immediately from the current colon definition.
; Also used internally by the compiler for the terminating semicolon.
MakeDef "EXIT"
XT_EXIT:
    jmp EXIT_RUNTIME

 ; Internal runtime execution tokens. These existing stubs are the XTs
 ; emitted by the compiler; keep them in place (no extra runtime jump).
 ; RuntimeName supplies SEE-only metadata immediately before each XT.
 RuntimeName "BRANCH"
XT_BRANCH:
    jmp BRANCH_RUNTIME
 RuntimeName "0BRANCH"
XT_0BRANCH:
    jmp ZBRANCH_RUNTIME
 RuntimeName "(?DO)"
XT_QDO_RUNTIME:
    jmp QDO_RUNTIME
 RuntimeName "(DO)"
XT_DO_RUNTIME:
    jmp DO_RUNTIME
 RuntimeName "(LOOP)"
XT_LOOP_RUNTIME:
    jmp LOOP_RUNTIME
 RuntimeName "(+LOOP)"
XT_PLUS_LOOP_RUNTIME:
    jmp PLUS_LOOP_RUNTIME

; I ( -- index )
; Read the innermost DO loop's index from the existing Forth return stack.
; DO stores [index low, index high, limit low, limit high] and forth_rp
; points just past the limit. Valid within the definition owning the loop.
MakeDef "I"
XT_I:
    movw XL, FRP_L
    ; Check that at least one four-byte loop frame could be present.
    cpi XH, high(return_stack)
    brne I_FRAME_POSSIBLE
    cpi XL, 4
    brsh I_FRAME_POSSIBLE
    jmp RETURN_UNDERFLOW_NEXT
I_FRAME_POSSIBLE:
    sbiw XL, 4
    ld r24, X+
    ld r25, X
    rjmp LOOP_INDEX_PUSH

; J ( -- outer-index )
; Read the next enclosing DO loop's index. The inner loop uses 4 bytes,
; so the outer index begins eight bytes below forth_rp. Both DO loops
; must belong to the current colon definition (standard Forth usage).
MakeDef "J"
XT_J:
    movw XL, FRP_L
    cpi XH, high(return_stack)
    brne J_FRAMES_POSSIBLE
    cpi XL, 8
    brsh J_FRAMES_POSSIBLE
    jmp RETURN_UNDERFLOW_NEXT
J_FRAMES_POSSIBLE:
    sbiw XL, 8
    ld r24, X+
    ld r25, X
LOOP_INDEX_PUSH:
    cpi YH, high(data_stack+256)
    brlo LOOP_INDEX_HAS_ROOM
    jmp WORD_OVERFLOW_NEXT
LOOP_INDEX_HAS_ROOM:
    st Y+, r24
    st Y+, r25
    jmp NEXT

; UNLOOP ( R: loop-frame -- )
; Discard the innermost DO loop's index and limit (4 bytes).
; Use before EXIT from within a counted loop. The caller's saved IP
; remains below the discarded loop frame on the software return stack.
; This is only valid while the current definition owns an active DO loop.
MakeDef "UNLOOP"
XT_UNLOOP:
    movw r26, FRP_L
    ; Return-stack region is 0x2C00..0x2CFF; require >=4 bytes.
    cpi r27, high(return_stack)
    brne UNLOOP_FRAME_POSSIBLE
    cpi r26, 4
    brsh UNLOOP_FRAME_POSSIBLE
    jmp RETURN_UNDERFLOW_NEXT
UNLOOP_FRAME_POSSIBLE:
    sbiw r26, 4
    movw FRP_L, r26
    jmp NEXT

 ; HERE ( -- addr ): next free unified RAM dictionary byte address.
; Diagnostic primitive; leaves compiler and allocation pointers unchanged.
MakeDef "HERE"
XT_HERE:
    lds r24, ram_thread_here
    lds r25, ram_thread_here+1
    cpi YH, high(data_stack+256)
    brsh HERE_DONE
    st Y+, r24
    st Y+, r25
HERE_DONE:
    jmp NEXT

; ALLOT ( n -- ): advance unified HERE by n bytes.
; Reject negative sizes and allocation beyond 0x3800.
MakeDef "ALLOT"
XT_ALLOT:
    ldi r16, high(data_stack)
    cpi YL, low(data_stack)
    cpc YH, r16
    breq ALLOT_UNDER
    ld r25, -Y
    ld r24, -Y
    ; No negative ALLOT: it could overwrite live dictionary entries.
    sbrc r25, 7
    rjmp ALLOT_NEGATIVE
    lds XL, ram_here
    lds XH, ram_here+1
    add XL, r24
    adc XH, r25
    ; HERE may equal the exclusive dictionary end.
    cpi XL, low(RAM_DICT_END)
    ldi r16, high(RAM_DICT_END)
    cpc XH, r16
    brlo ALLOT_OK
    breq ALLOT_OK
ALLOT_INVALID:
    ; Restore n on failure; the two bytes were just popped.
    adiw YL, 2
    jmp DICT_FULL_NEXT
ALLOT_NEGATIVE:
    adiw YL, 2
    jmp ALLOT_INVALID_NEXT
ALLOT_OK:
    sts ram_here, XL
    sts ram_here+1, XH
    sts ram_thread_here, XL
    sts ram_thread_here+1, XH
    jmp NEXT
ALLOT_UNDER:
    jmp WORD_UNDERFLOW_NEXT

; , ( x -- ): store one 16-bit cell at HERE, advance HERE by two.
; Works on odd addresses too, though the next CREATE aligns its header.
MakeDef ","
XT_COMMA:
    lds XL, ram_here
    lds XH, ram_here+1
    cpi XH, RAM_DICT_LAST_PAGE
    brlo COMMA_ROOM
    brne COMMA_FULL
    cpi XL, 0xFF
    brsh COMMA_FULL
COMMA_ROOM:
    ldi r16, high(data_stack)
    cpi YL, low(data_stack)
    cpc YH, r16
    breq COMMA_UNDER
    ld r25, -Y
    ld r24, -Y
    st X+, r24
    st X+, r25
    sts ram_here, XL
    sts ram_here+1, XH
    sts ram_thread_here, XL
    sts ram_thread_here+1, XH
    jmp NEXT
COMMA_FULL:
    jmp DICT_FULL_NEXT
COMMA_UNDER:
    jmp WORD_UNDERFLOW_NEXT

; C, ( char -- ): store the low byte at HERE and advance HERE by one.
; Keep both unified dictionary pointers synchronized; reject a full dictionary.
MakeDef "C,"
XT_CCOMMA:
    ldi r16, high(data_stack+0)
    cpi YL, low(data_stack+0)
    cpc YH, r16
    breq CCOMMA_UNDER
    lds XL, ram_here
    lds XH, ram_here+1
    cpi XH, high(RAM_DICT_END)
    brsh CCOMMA_FULL
    ld r25, -Y
    ld r24, -Y
    st X+, r24
    sts ram_here, XL
    sts ram_here+1, XH
    sts ram_thread_here, XL
    sts ram_thread_here+1, XH
    jmp NEXT
CCOMMA_FULL:
    jmp DICT_FULL_NEXT
CCOMMA_UNDER:
    jmp WORD_UNDERFLOW_NEXT

; @ ( addr -- x ): fetch little-endian 16-bit cell from SRAM.
MakeDef "@"
XT_FETCH:
    ldi r16, high(data_stack)
    cpi YL, low(data_stack)
    cpc YH, r16
    brne FETCH_HAS_ARG
    jmp WORD_UNDERFLOW_NEXT
FETCH_HAS_ARG:
    ld XH, -Y
    ld XL, -Y
    ld r24, X+
    ld r25, X
    st Y+, r24
    st Y+, r25
    jmp NEXT

; ! ( x addr -- ): store little-endian 16-bit cell to SRAM.
MakeDef "!"
XT_STORE:
    ldi r16, high(data_stack+4)
    cpi YL, low(data_stack+4)
    cpc YH, r16
    brsh STORE_HAS_ARGS
    jmp WORD_UNDERFLOW_NEXT
STORE_HAS_ARGS:
    ld XH, -Y
    ld XL, -Y
    ld r25, -Y
    ld r24, -Y
    st X+, r24
    st X, r25
    jmp NEXT

; C@ ( c-addr -- char ): fetch unsigned byte, zero-extended.
MakeDef "C@"
XT_CFETCH:
    ldi r16, high(data_stack)
    cpi YL, low(data_stack)
    cpc YH, r16
    brne CFETCH_HAS_ARG
    jmp WORD_UNDERFLOW_NEXT
CFETCH_HAS_ARG:
    ld XH, -Y
    ld XL, -Y
    ld r24, X
    st Y+, r24
    st Y+, ZERO
    jmp NEXT

; C! ( char c-addr -- ): store low byte to SRAM.
MakeDef "C!"
XT_CSTORE:
    ldi r16, high(data_stack+4)
    cpi YL, low(data_stack+4)
    cpc YH, r16
    brsh CSTORE_HAS_ARGS
    jmp WORD_UNDERFLOW_NEXT
CSTORE_HAS_ARGS:
    ld XH, -Y
    ld XL, -Y
    ld r25, -Y
    ld r24, -Y
    st X, r24
    jmp NEXT


; ===== Signed arithmetic: direct stack access and jump continuations =====
; r26 is scratch result mode; r2:r3 (IP) and r4:r5 (FRP) untouched.
; MUL16_FULL: r25:r24 * r23:r22 -> r11:r10:r9:r8 (32-bit signed).
; Uses four 8x8 unsigned MULs and sign corrections. r1 restored to zero.
MUL16_FULL:
    mov r14, r25                ; original sign bytes (r4:r5 reserved for FRP)
    mov r15, r23
    mul r24, r22
    movw r8, r0
    clr r10
    clr r11
    mul r25, r22
    add r9, r0
    adc r10, r1
    adc r11, ZERO
    mul r24, r23
    add r9, r0
    adc r10, r1
    adc r11, ZERO
    mul r25, r23
    add r10, r0
    adc r11, r1
    ; signed correction: subtract other operand from high word
    sbrs r14, 7
    rjmp MUL_NO_SIGN_A
    sub r10, r22
    sbc r11, r23
MUL_NO_SIGN_A:
    sbrs r15, 7
    rjmp MUL_NO_SIGN_B
    sub r10, r24
    sbc r11, r25
MUL_NO_SIGN_B:
    clr r1
    tst r26
    brne MUL_DIVIDE
    st Y+, r8
    st Y+, r9
    st Y+, r10
    st Y+, r11
    jmp NEXT
MUL_DIVIDE:
    rjmp DIV32_16

; DIV32_16: signed 32-bit r11:r10:r9:r8 divided by signed 16-bit r21:r20.
; Result: quotient r11:r10:r9:r8, remainder r13:r12 (signed, follows dividend).
; Carry set on zero divisor or quotient outside signed 16-bit range.
; Uses unsigned 32-bit restoring division, 32 iterations.
DIV32_16:
    mov r18, r11                ; dividend sign
    mov r19, r21                 ; divisor sign
    mov r16, r20
    or r16, r21
    brne DIV_DIVISOR_OK
    jmp DIV_ZERO_NEXT
DIV_DIVISOR_OK:
    sbrs r11, 7
    rjmp DIV_NUM_POS
    com r8
    com r9
    com r10
    com r11
    ldi r16, 1
    add r8, r16
    adc r9, ZERO
    adc r10, ZERO
    adc r11, ZERO
DIV_NUM_POS:
    sbrs r21, 7
    rjmp DIV_DEN_POS
    com r20
    com r21
    ldi r16, 1
    add r20, r16
    adc r21, ZERO
DIV_DEN_POS:
    clr r12
    clr r13
    clr r14
    clr r15
    ldi r17, 32
DIV_BIT:
    lsl r8
    rol r9
    rol r10
    rol r11
    rol r12
    rol r13
    rol r14
    rol r15
    ; remainder >= unsigned divisor? high bytes nonzero imply yes.
    tst r15
    brne DIV_SUB
    tst r14
    brne DIV_SUB
    cp r12, r20
    cpc r13, r21
    brlo DIV_NO_SUB
DIV_SUB:
    sub r12, r20
    sbc r13, r21
    sbc r14, ZERO
    sbc r15, ZERO
    ldi r16, 1
    or r8, r16                ; quotient low bit
DIV_NO_SUB:
    dec r17
    brne DIV_BIT
    ; sign quotient = dividend xor divisor
    mov r16, r18
    eor r16, r19
    sbrs r16, 7
    rjmp DIV_QUOT_POS
    com r8
    com r9
    com r10
    com r11
    ldi r16, 1
    add r8, r16
    adc r9, ZERO
    adc r10, ZERO
    adc r11, ZERO
DIV_QUOT_POS:
    sbrs r18, 7
    rjmp DIV_REM_POS
    com r12
    com r13
    ldi r16, 1
    add r12, r16
    adc r13, ZERO
DIV_REM_POS:
    ; signed 16-bit quotient must be sign extension of low word
    mov r16, r9
    lsl r16
    sbc r16, r16               ; 0x00 if positive, 0xff if negative
    cp r10, r16
    brne DIV_BAD
    cp r11, r16
    brne DIV_BAD
    rjmp ARITH_RESULT
DIV_BAD:
    jmp ARITH_OVERFLOW_NEXT

DIV_TWO_CELLS:
    ld r21, -Y
    ld r20, -Y
    ld r9, -Y
    ld r8, -Y
    mov r16, r20
    or r16, r21
    brne DIV16_NONZERO
    jmp DIV_ZERO_NEXT
DIV16_NONZERO:
    mov r18, r9                 ; dividend sign
    mov r19, r9
    eor r19, r21                ; quotient sign
    ldi r16, 1
    sbrs r9, 7
    rjmp DIV16_NUM_POS
    com r8
    com r9
    add r8, r16
    adc r9, ZERO
DIV16_NUM_POS:
    sbrs r21, 7
    rjmp DIV16_DEN_POS
    com r20
    com r21
    add r20, r16
    adc r21, ZERO
DIV16_DEN_POS:
    clr r12
    clr r13
    ldi r17, 16
DIV16_BIT:
    lsl r8
    rol r9
    rol r12
    rol r13
    cp r12, r20
    cpc r13, r21
    brlo DIV16_NO_SUB
    sub r12, r20
    sbc r13, r21
    or r8, r16
DIV16_NO_SUB:
    dec r17
    brne DIV16_BIT
    sbrs r19, 7
    rjmp DIV16_POS_QUOT
    com r8
    com r9
    add r8, r16
    adc r9, ZERO
    rjmp DIV16_REM_SIGN
DIV16_POS_QUOT:
    sbrc r9, 7                  ; +32768 cannot fit a signed cell
    rjmp DIV16_BAD
DIV16_REM_SIGN:
    sbrs r18, 7
    rjmp DIV16_OK
    com r12
    com r13
    add r12, r16
    adc r13, ZERO
DIV16_OK:
    rjmp ARITH_RESULT
DIV16_BAD:
    jmp ARITH_OVERFLOW_NEXT

; r26 mode: 1 quotient, 2 remainder, 3 both (remainder first).
ARITH_RESULT:
    sbrs r26, 1
    rjmp ARITH_QUOT
    st Y+, r12
    st Y+, r13
ARITH_QUOT:
    sbrs r26, 0
    rjmp ARITH_DONE
    st Y+, r8
    st Y+, r9
ARITH_DONE:
    jmp NEXT

MakeDef "/MOD"
XT_SLASH_MOD:
    ldi r16, high(data_stack+4)
    cpi YL, low(data_stack+4)
    cpc YH, r16
    brsh XT_SLASH_MOD_ARGS
    jmp WORD_UNDERFLOW_NEXT
XT_SLASH_MOD_ARGS:
    ldi r26, 3
    jmp DIV_TWO_CELLS

MakeDef "/"
XT_SLASH:
    ldi r16, high(data_stack+4)
    cpi YL, low(data_stack+4)
    cpc YH, r16
    brsh XT_SLASH_ARGS
    jmp WORD_UNDERFLOW_NEXT
XT_SLASH_ARGS:
    ldi r26, 1
    jmp DIV_TWO_CELLS

MakeDef "MOD"
XT_MOD:
    ldi r16, high(data_stack+4)
    cpi YL, low(data_stack+4)
    cpc YH, r16
    brsh XT_MOD_ARGS
    jmp WORD_UNDERFLOW_NEXT
XT_MOD_ARGS:
    ldi r26, 2
    jmp DIV_TWO_CELLS

MakeDef "M*"
XT_MSTAR:
    ldi r16, high(data_stack+4)
    cpi YL, low(data_stack+4)
    cpc YH, r16
    brsh XT_MSTAR_ARGS
    jmp WORD_UNDERFLOW_NEXT
XT_MSTAR_ARGS:
    ldi r26, 0
    ld r23, -Y
    ld r22, -Y
    ld r25, -Y
    ld r24, -Y
    jmp MUL16_FULL

; * ( n1 n2 -- n3 ) low 16 bits of product.
MakeDef "*"
XT_STAR:
    ldi r16, high(data_stack+4)
    cpi YL, low(data_stack+4)
    cpc YH, r16
    brsh ARITH_SKIP_8
    jmp WORD_UNDERFLOW_NEXT
ARITH_SKIP_8:
    ld r23, -Y
    ld r22, -Y
    ld r25, -Y
    ld r24, -Y
    ; Low 16 bits are identical for signed and unsigned multiplication.
    mul r24, r22
    movw r8, r0
    mul r25, r22
    add r9, r0
    mul r24, r23
    add r9, r0
    clr r1
    st Y+, r8
    st Y+, r9
    jmp NEXT

MakeDef "*/"
XT_STAR_SLASH:
    ldi r16, high(data_stack+6)
    cpi YL, low(data_stack+6)
    cpc YH, r16
    brsh XT_STAR_SLASH_ARGS
    jmp WORD_UNDERFLOW_NEXT
XT_STAR_SLASH_ARGS:
    ldi r26, 1
    ld r21, -Y
    ld r20, -Y
    ld r23, -Y
    ld r22, -Y
    ld r25, -Y
    ld r24, -Y
    jmp MUL16_FULL

MakeDef "*/MOD"
XT_STAR_SLASH_MOD:
    ldi r16, high(data_stack+6)
    cpi YL, low(data_stack+6)
    cpc YH, r16
    brsh XT_STAR_SLASH_MOD_ARGS
    jmp WORD_UNDERFLOW_NEXT
XT_STAR_SLASH_MOD_ARGS:
    ldi r26, 3
    ld r21, -Y
    ld r20, -Y
    ld r23, -Y
    ld r22, -Y
    ld r25, -Y
    ld r24, -Y
    jmp MUL16_FULL

MakeDef "R.S"
XT_RDOTS:
    jmp DUMP_RETURN_STACK


; GPIO words share a jump-based validator and dispatcher.
MakeDef "PIN-OUTPUT"
XT_PIN_OUTPUT:
    ldi r20, 1
    jmp GPIO_GET_PIN

MakeDef "PIN-INPUT"
XT_PIN_INPUT:
    ldi r20, 2
    jmp GPIO_GET_PIN

MakeDef "PIN-HIGH"
XT_PIN_HIGH:
    ldi r20, 5
    jmp GPIO_GET_PIN

MakeDef "PIN-LOW"
XT_PIN_LOW:
    ldi r20, 6
    jmp GPIO_GET_PIN

MakeDef "PIN-TOGGLE"
XT_PIN_TOGGLE:
    ldi r20, 7
    jmp GPIO_GET_PIN

MakeDef "PIN@"
XT_PIN_READ:
    ldi r20, 8
    jmp GPIO_GET_PIN

MakeDef "PIN-OUTPUT?"
XT_PIN_DIRECTION:
    ldi r20, 0
    jmp GPIO_GET_PIN

; v0.7f: SEE RAM and generic Flash colon threads, including inline operands.
; SEE name -- show RAM colon threads and generic Flash colon threads.
; Unrecognised cells print as unsigned decimal. Inline literals and
; strings are decoded; branch operands print signed relative byte offsets.
; SEE is intended for interpret mode: SEE NAME.
.if ENABLE_SEE
SEE_NEXT_NAME:
    ldi r22, low(SEE_TOKEN_RETURN)
    ldi r23, high(SEE_TOKEN_RETURN)
    jmp TOKEN_NEXT_CONT
SEE_TOKEN_RETURN:
    brcc SEE_TOKEN_OK
    jmp SEE_MISSING
SEE_TOKEN_OK:
    ldi r20, low(SEE_RAM_LOOKUP_DONE)
    ldi r21, high(SEE_RAM_LOOKUP_DONE)
    jmp FIND_RAM_WORD
SEE_RAM_LOOKUP_DONE:
    brcs SEE_WORD_OK_SKIP
    jmp SEE_WORD_OK
SEE_WORD_OK_SKIP:
    ; The normal interpreter searches Flash after RAM. SEE must too.
    ldi r20, low(SEE_FLASH_LOOKUP_DONE)
    ldi r21, high(SEE_FLASH_LOOKUP_DONE)
    jmp FIND_FLASH_WORD
SEE_FLASH_LOOKUP_DONE:
    brcc SEE_FLASH_WORD_OK
    jmp SEE_MISSING
SEE_FLASH_WORD_OK:
    ; Generic detection: Flash colon definitions start with JMP DOCOL.
    ; XT is a Flash WORD address. LPM uses a Flash BYTE address.
    movw r8, r24
    movw ZL, r24
    lsl ZL
    rol ZH
    lpm r16, Z+
    lpm r17, Z+
    ; AVR JMP opcode low word: 0x940C for addresses below 64K words.
    cpi r16, 0x0C
    brne SEE_FLASH_PRIMITIVE
    cpi r17, 0x94
    brne SEE_FLASH_PRIMITIVE
    ; Confirm target is DOCOL; do not interpret other JMP primitives.
    lpm r16, Z+
    lpm r17, Z+
    ldi r18, low(DOCOL)
    ldi r19, high(DOCOL)
    cp r16, r18
    cpc r17, r19
    breq SEE_FLASH_COLON
SEE_FLASH_PRIMITIVE:
    movw r24, r8
    ldi r16, low(SEE_FINISH)
    mov r0, r16
    ldi r16, high(SEE_FINISH)
    mov r1, r16
    jmp SEE_PRINT_XT
SEE_FLASH_COLON:
    ; XT is a Flash WORD address. JMP DOCOL occupies two words;
    ; convert XT+2 to a Flash BYTE pointer for LPM.
    movw r24, r8
    adiw r24, 2
    lsl r24
    rol r25
    movw r12, r24
    ldi r16, 64             ; token safety limit if EXIT is missing
    mov r10, r16
    clr r11
SEE_FLASH_CELL_LOOP:
    tst r10
    brne SEE_FLASH_CELL_READ
    jmp SEE_FINISH
SEE_FLASH_CELL_READ:
    dec r10
    movw ZL, r12
    lpm r24, Z+
    lpm r25, Z+
    movw r12, ZL
    ldi r16, low(SEE_FLASH_TOKEN_RETURN)
    mov r0, r16
    ldi r16, high(SEE_FLASH_TOKEN_RETURN)
    mov r1, r16
    jmp SEE_PRINT_XT
SEE_FLASH_TOKEN_RETURN:
    movw ZL, r12
    sbiw ZL, 2
    lpm r20, Z+
    lpm r21, Z
    ; EXIT has no inline operand. Test before output clobbers r21:r20.
    ldi r18, low(XT_EXIT)
    ldi r19, high(XT_EXIT)
    cp r20, r18
    cpc r21, r19
    brne SEE_F_NOT_EXIT
    jmp SEE_FINISH
SEE_F_NOT_EXIT:
    ; Flash inline operands. r12:r13 is the next Flash BYTE address.
    ; r10 is a 32-token safety budget (not a byte count).
    ldi r18, low(LIT_RUNTIME)
    ldi r19, high(LIT_RUNTIME)
    cp r20, r18
    cpc r21, r19
    brne SEE_F_CHECK_STRING1
    jmp SEE_F_LITERAL
SEE_F_CHECK_STRING1:
    ldi r18, low(XT_DOT_QUOTE)
    ldi r19, high(XT_DOT_QUOTE)
    cp r20, r18
    cpc r21, r19
    brne SEE_F_CHECK_STRING2
    jmp SEE_F_STRING
SEE_F_CHECK_STRING2:
    ldi r18, low(XT_S_QUOTE)
    ldi r19, high(XT_S_QUOTE)
    cp r20, r18
    cpc r21, r19
    brne SEE_F_CHECK_BRANCH1
    jmp SEE_F_STRING
SEE_F_CHECK_BRANCH1:
    ldi r18, low(XT_BRANCH)
    ldi r19, high(XT_BRANCH)
    cp r20, r18
    cpc r21, r19
    brne SEE_F_CHECK_BRANCH2
    jmp SEE_F_BRANCH
SEE_F_CHECK_BRANCH2:
    ldi r18, low(XT_0BRANCH)
    ldi r19, high(XT_0BRANCH)
    cp r20, r18
    cpc r21, r19
    brne SEE_F_CHECK_BRANCH3
    jmp SEE_F_BRANCH
SEE_F_CHECK_BRANCH3:
    ldi r18, low(XT_QDO_RUNTIME)
    ldi r19, high(XT_QDO_RUNTIME)
    cp r20, r18
    cpc r21, r19
    brne SEE_F_CHECK_BRANCH4
    jmp SEE_F_BRANCH
SEE_F_CHECK_BRANCH4:
    ldi r18, low(XT_LOOP_RUNTIME)
    ldi r19, high(XT_LOOP_RUNTIME)
    cp r20, r18
    cpc r21, r19
    brne SEE_F_CHECK_BRANCH5
    jmp SEE_F_BRANCH
SEE_F_CHECK_BRANCH5:
    ldi r18, low(XT_PLUS_LOOP_RUNTIME)
    ldi r19, high(XT_PLUS_LOOP_RUNTIME)
    cp r20, r18
    cpc r21, r19
    breq SEE_RANGE_17
    jmp SEE_FLASH_MORE
SEE_RANGE_17:
    jmp SEE_F_BRANCH

SEE_F_LITERAL:
    ldi char, ' '
    ldi ZL, low(SEE_SEND_RETURN_1)
    ldi ZH, high(SEE_SEND_RETURN_1)
    jmp RADIO_CHAR_CONT
SEE_SEND_RETURN_1:
    movw ZL, r12
    lpm r24, Z+
    lpm r25, Z+
    movw r12, ZL
    ldi r16, low(SEE_NUM_RETURN_1)
    mov r0, r16
    ldi r16, high(SEE_NUM_RETURN_1)
    mov r1, r16
    jmp SEE_NUM_UNSIGNED
SEE_NUM_RETURN_1:
    jmp SEE_FLASH_MORE

SEE_F_BRANCH:
    ; Print the inline operand as stored, unsigned. Flash branches
    ; have no compiler support yet, so do not assume target units.
    ldi char, ' '
    ldi ZL, low(SEE_SEND_RETURN_2)
    ldi ZH, high(SEE_SEND_RETURN_2)
    jmp RADIO_CHAR_CONT
SEE_SEND_RETURN_2:
    movw ZL, r12
    lpm r24, Z+
    lpm r25, Z+
    movw r12, ZL
    ldi r16, low(SEE_NUM_RETURN_2)
    mov r0, r16
    ldi r16, high(SEE_NUM_RETURN_2)
    mov r1, r16
    jmp SEE_NUM_UNSIGNED
SEE_NUM_RETURN_2:
    jmp SEE_FLASH_MORE

SEE_F_STRING:
    ; Count cell, then ceil(count/2) packed Flash bytes.
    ; Reject lengths >120, as does the existing RAM SEE path.
    movw ZL, r12
    lpm r8, Z+
    lpm r9, Z+
    movw r12, ZL
    tst r9
    breq SEE_F_STR_CHECK_LEN
    jmp SEE_FINISH
SEE_F_STR_CHECK_LEN:
    mov r16, r8              ; CPI requires r16..r31
    cpi r16, 121
    brlo SEE_F_STR_START
    jmp SEE_FINISH
SEE_F_STR_START:
    ldi char, ' '
    ldi ZL, low(SEE_SEND_RETURN_3)
    ldi ZH, high(SEE_SEND_RETURN_3)
    jmp RADIO_CHAR_CONT
SEE_SEND_RETURN_3:
SEE_F_STR_CHAR:
    tst r8
    breq SEE_F_STR_END
    movw ZL, r12
    lpm char, Z+
    movw r12, ZL
    ldi ZL, low(SEE_SEND_RETURN_4)
    ldi ZH, high(SEE_SEND_RETURN_4)
    jmp RADIO_CHAR_CONT
SEE_SEND_RETURN_4:
    dec r8
    jmp SEE_F_STR_CHAR
SEE_F_STR_END:
    sbrc r12, 0
    inc r12
    ldi char, '"'
    ldi ZL, low(SEE_SEND_RETURN_5)
    ldi ZH, high(SEE_SEND_RETURN_5)
    jmp RADIO_CHAR_CONT
SEE_SEND_RETURN_5:
    jmp SEE_FLASH_MORE

SEE_FLASH_MORE:
    ldi char, ' '
    ldi ZL, low(SEE_SEND_RETURN_6)
    ldi ZH, high(SEE_SEND_RETURN_6)
    jmp RADIO_CHAR_CONT
SEE_SEND_RETURN_6:
    jmp SEE_FLASH_CELL_LOOP
SEE_WORD_OK:
    ; r25:r24 is the trampoline XT (SRAM address, word-mapped).
    ; Locate the matching header, retaining the start of the next newer
    ; definition as the exclusive upper bound of this definition.
    movw r8, r24                ; wanted XT
    lds r10, ram_thread_here   ; end boundary low
    lds r11, ram_thread_here+1 ; end boundary high
    lds r12, ram_latest
    lds r13, ram_latest+1
SEE_FIND_HEADER:
    mov r18, r12
    or r18, r13
    brne SEE_HEADER_PRESENT
    jmp SEE_MISSING
SEE_HEADER_PRESENT:
    movw XL, r12
    ld r14, X+                 ; link low
    ld r15, X+                 ; link high
    ld r17, X+                 ; name length
    add XL, r17
    clr r18
    adc XH, r18
    sbrs r17, 0
    adiw XL, 1
    ld r24, X+
    ld r25, X
    cp r24, r8
    cpc r25, r9
    breq SEE_FOUND
    movw r10, r12              ; newer header bounds older body
    movw r12, r14
    rjmp SEE_FIND_HEADER
SEE_FOUND:
    ; XT points to code field. Thread starts two bytes after code field.
    movw r12, r8
    ldi r16, 2
    add r12, r16
    clr r16
    adc r13, r16
SEE_CELL_LOOP:
    cp r12, r10
    cpc r13, r11
    brlo SEE_CELL_BODY
    jmp SEE_FINISH
SEE_CELL_BODY:
    movw XL, r12
    ld r24, X+
    ld r25, X+
    movw r12, XL
    ldi r16, low(SEE_RAM_TOKEN_RETURN)
    mov r0, r16
    ldi r16, high(SEE_RAM_TOKEN_RETURN)
    mov r1, r16
    jmp SEE_PRINT_XT
SEE_RAM_TOKEN_RETURN:
    movw ZL, r12
    sbiw ZL, 2
    ld r20, Z+
    ld r21, Z

    ; LIT consumes exactly one following 16-bit data cell.
    ldi r18, low(LIT_RUNTIME)
    ldi r19, high(LIT_RUNTIME)
    cp r20, r18
    cpc r21, r19
    brne SEE_COMPARE_NEXT_1
    jmp SEE_INLINE_LITERAL
SEE_COMPARE_NEXT_1:

    ; Both string runtime primitives consume a count cell and packed bytes.
    ldi r18, low(XT_DOT_QUOTE)
    ldi r19, high(XT_DOT_QUOTE)
    cp r20, r18
    cpc r21, r19
    brne SEE_COMPARE_NEXT_2
    jmp SEE_INLINE_STRING
SEE_COMPARE_NEXT_2:
    ldi r18, low(XT_S_QUOTE)
    ldi r19, high(XT_S_QUOTE)
    cp r20, r18
    cpc r21, r19
    brne SEE_COMPARE_NEXT_3
    jmp SEE_INLINE_STRING
SEE_COMPARE_NEXT_3:

    ; Branch runtimes have a single inline 16-bit destination cell.
    ; Compare against the actual compiled XT stubs, not their JMP targets.
    ldi r18, low(XT_BRANCH)
    ldi r19, high(XT_BRANCH)
    cp r20, r18
    cpc r21, r19
    brne SEE_COMPARE_NEXT_4
    jmp SEE_INLINE_BRANCH
SEE_COMPARE_NEXT_4:
    ldi r18, low(XT_0BRANCH)
    ldi r19, high(XT_0BRANCH)
    cp r20, r18
    cpc r21, r19
    brne SEE_COMPARE_NEXT_5
    jmp SEE_INLINE_BRANCH
SEE_COMPARE_NEXT_5:
    ldi r18, low(XT_LOOP_RUNTIME)
    ldi r19, high(XT_LOOP_RUNTIME)
    cp r20, r18
    cpc r21, r19
    brne SEE_COMPARE_NEXT_6
    jmp SEE_INLINE_BRANCH
SEE_COMPARE_NEXT_6:
    ldi r18, low(XT_PLUS_LOOP_RUNTIME)
    ldi r19, high(XT_PLUS_LOOP_RUNTIME)
    cp r20, r18
    cpc r21, r19
    brne SEE_COMPARE_NEXT_7
    jmp SEE_INLINE_BRANCH
SEE_COMPARE_NEXT_7:
    ldi r18, low(XT_QDO_RUNTIME)
    ldi r19, high(XT_QDO_RUNTIME)
    cp r20, r18
    cpc r21, r19
    brne SEE_COMPARE_NEXT_8
    jmp SEE_INLINE_BRANCH
SEE_COMPARE_NEXT_8:
SEE_CELL_SPACE:
    ldi char, ' '
    ldi ZL, low(SEE_SEND_RETURN_7)
    ldi ZH, high(SEE_SEND_RETURN_7)
    jmp RADIO_CHAR_CONT
SEE_SEND_RETURN_7:
    jmp SEE_CELL_LOOP

SEE_INLINE_LITERAL:
    ; Keep the data cell out of XT-to-name lookup.
    movw r18, r12
    subi r18, low(-2)
    sbci r19, high(-2)
    cp r10, r18
    cpc r11, r19
    brsh SEE_LIT_HAS_CELL
    jmp SEE_CELL_SPACE        ; truncated body
SEE_LIT_HAS_CELL:
    ldi char, ' '
    ldi ZL, low(SEE_SEND_RETURN_8)
    ldi ZH, high(SEE_SEND_RETURN_8)
    jmp RADIO_CHAR_CONT
SEE_SEND_RETURN_8:
    movw XL, r12
    ld r24, X+
    ld r25, X+
    movw r12, XL
    ldi r16, low(SEE_NUM_RETURN_3)
    mov r0, r16
    ldi r16, high(SEE_NUM_RETURN_3)
    mov r1, r16
    jmp SEE_NUM_UNSIGNED
SEE_NUM_RETURN_3:
    jmp SEE_CELL_SPACE

; Branch operands are absolute SRAM byte addresses. Display signed
; displacement in bytes from the address of the operand cell itself.
; r12:r13 points to that operand; r10:r11 bounds the definition.
SEE_INLINE_BRANCH:
    movw r18, r12
    subi r18, low(-2)
    sbci r19, high(-2)
    cp r10, r18
    cpc r11, r19
    brsh SEE_BRANCH_HAS_CELL
    jmp SEE_CELL_SPACE
SEE_BRANCH_HAS_CELL:
    ldi char, ' '
    ldi ZL, low(SEE_SEND_RETURN_9)
    ldi ZH, high(SEE_SEND_RETURN_9)
    jmp RADIO_CHAR_CONT
SEE_SEND_RETURN_9:
    movw XL, r12
    ld r24, X+
    ld r25, X+
    ; Destination is stored as mirrored Flash BYTE address (SRAM * 2).
    ; Convert to SRAM byte address before calculating signed displacement.
    lsr r25
    ror r24
    sub r24, r12
    sbc r25, r13
    movw r12, XL
    ldi r16, low(SEE_NUM_RETURN_4)
    mov r0, r16
    ldi r16, high(SEE_NUM_RETURN_4)
    mov r1, r16
    jmp SEE_NUM_SIGNED
SEE_NUM_RETURN_4:
    jmp SEE_CELL_SPACE

SEE_INLINE_STRING:
    ; The next cell is the byte count, followed by ceil(count/2) cells.
    movw r18, r12
    subi r18, low(-2)
    sbci r19, high(-2)
    cp r10, r18
    cpc r11, r19
    brsh SEE_STRING_HAS_COUNT
    jmp SEE_CELL_SPACE
SEE_STRING_HAS_COUNT:
    movw XL, r12
    ld r8, X+                 ; length low
    ld r9, X+                 ; length high
    movw r12, XL
    ; Ensure the entire packed string is within the current definition.
    ; length <= 120 by the existing compiler, but validate here too.
    tst r9
    breq SEE_STRING_LEN_HIGH_OK
    jmp SEE_CELL_SPACE
SEE_STRING_LEN_HIGH_OK:
    mov r18, r8
    cpi r18, 121
    brlo SEE_STRING_LEN_OK
    jmp SEE_CELL_SPACE
SEE_STRING_LEN_OK:
    mov r18, r8
    inc r18
    lsr r18                   ; ceil(length/2) cells
    lsl r18                   ; bytes occupied
    movw r20, r12
    add r20, r18
    clr r19
    adc r21, r19
    cp r10, r20
    cpc r11, r21
    brsh SEE_STRING_BOUNDS_OK
    jmp SEE_CELL_SPACE
SEE_STRING_BOUNDS_OK:
    ldi char, ' '
    ldi ZL, low(SEE_SEND_RETURN_10)
    ldi ZH, high(SEE_SEND_RETURN_10)
    jmp RADIO_CHAR_CONT
SEE_SEND_RETURN_10:
    ; Print characters directly. The runtime name already includes the
    ; opening quote, so only the closing quote is emitted here.
SEE_STRING_CHAR:
    tst r8
    breq SEE_STRING_END
    movw XL, r12
    ld char, X+
    movw r12, XL
    ldi ZL, low(SEE_SEND_RETURN_11)
    ldi ZH, high(SEE_SEND_RETURN_11)
    jmp RADIO_CHAR_CONT
SEE_SEND_RETURN_11:
    dec r8
    jmp SEE_STRING_CHAR
SEE_STRING_END:
    ; Skip padding when length was odd.
    sbrc r12, 0
    inc r12
    ldi char, '"'
    ldi ZL, low(SEE_SEND_RETURN_12)
    ldi ZH, high(SEE_SEND_RETURN_12)
    jmp RADIO_CHAR_CONT
SEE_SEND_RETURN_12:
    jmp SEE_CELL_SPACE
SEE_FINISH:
    jmp OUT_CR
SEE_MISSING:
    ldi char, '?'
    ldi ZL, low(SEE_SEND_RETURN_13)
    ldi ZH, high(SEE_SEND_RETURN_13)
    jmp RADIO_CHAR_CONT
SEE_SEND_RETURN_13:
    jmp OUT_CR

; SEE_PRINT_XT: resolve r25:r24 against linked RAM and Flash headers.
; Preserves SEE's current thread pointer (r13:r12) and end (r11:r10).
; Unmatched cells are printed as unsigned decimal, as in v0.6f.
SEE_PRINT_XT:
    movw r20, r24                ; desired XT
    lds r8, ram_latest
    lds r9, ram_latest+1
SEE_XT_RAM_NEXT:
    mov r18, r8
    or r18, r9
    breq SEE_XT_FLASH_START
    movw XL, r8
    ld r14, X+                 ; previous RAM header
    ld r15, X+
    ld r17, X+                 ; name length
    add XL, r17
    clr r18
    adc XH, r18
    sbrs r17, 0
    adiw XL, 1
    ld r24, X+
    ld r25, X
    cp r24, r20
    cpc r25, r21
    breq SEE_XT_RAM_MATCH
    movw r8, r14
    rjmp SEE_XT_RAM_NEXT
SEE_XT_RAM_MATCH:
    movw XL, r8
    adiw XL, 2                 ; name length field
    ld r17, X+
SEE_XT_RAM_PRINT:
    tst r17
    brne SEE_XT_RAM_CHAR
    jmp SEE_XT_DONE
SEE_XT_RAM_CHAR:
    ld char, X+
    ldi ZL, low(SEE_SEND_RETURN_14)
    ldi ZH, high(SEE_SEND_RETURN_14)
    jmp RADIO_CHAR_CONT
SEE_SEND_RETURN_14:
    dec r17
    rjmp SEE_XT_RAM_PRINT

SEE_XT_FLASH_START:
    lds r8, flash_latest
    lds r9, flash_latest+1
SEE_XT_FLASH_NEXT:
    mov r18, r8
    or r18, r9
    breq SEE_XT_UNKNOWN
    movw ZL, r8
    lsl ZL
    rol ZH
    lpm r14, Z+                ; previous Flash header (word address)
    lpm r15, Z+
    lpm r17, Z+                ; name length
    add ZL, r17
    clr r18
    adc ZH, r18
    sbrs r17, 0
    adiw ZL, 1
    lsr ZH                      ; code byte address -> word XT
    ror ZL
    cp ZL, r20
    cpc ZH, r21
    breq SEE_XT_FLASH_MATCH
    movw r8, r14
    rjmp SEE_XT_FLASH_NEXT
SEE_XT_FLASH_MATCH:
    movw ZL, r8
    lsl ZL
    rol ZH
    adiw ZL, 2                 ; name length field
    lpm r17, Z+
    movw XL, ZL
SEE_XT_FLASH_PRINT:
    tst r17
    brne SEE_XT_DONE_SKIP
	jmp SEE_XT_DONE
SEE_XT_DONE_SKIP:
    movw ZL, XL
    lpm char, Z+
    movw XL, ZL
    ldi ZL, low(SEE_SEND_RETURN_15)
    ldi ZH, high(SEE_SEND_RETURN_15)
    jmp RADIO_CHAR_CONT
SEE_SEND_RETURN_15:
    dec r17
    rjmp SEE_XT_FLASH_PRINT
SEE_XT_UNKNOWN:
    ; No linked dictionary entry: inspect optional name metadata immediately
    ; preceding the existing Flash runtime XT (no extra dispatch/jump).
    ; Avoid interpreting inline numbers or RAM trampoline XTs as Flash text.
    ; Reject a zero XT and the reserved trampoline range.
    ; Ordinary Flash routines (including LIT_RUNTIME) can be below 0x3800.
    mov r18, r20
    or r18, r21
    brne SEE_XT_CHECK_TRAMPOLINE
    jmp SEE_XT_NUMBER
SEE_XT_CHECK_TRAMPOLINE:
    mov r18, r21
    andi r18, 0xF8
    cpi r18, 0x30
    brne SEE_XT_METADATA
    jmp SEE_XT_NUMBER
SEE_XT_METADATA:

    ; r21:r20 is a Flash WORD address. Convert to byte address and step back.
    movw ZL, r20
    lsl ZL
    rol ZH
    sbiw ZL, 1
    lpm r17, Z                  ; candidate name length
    tst r17
    breq SEE_XT_NUMBER
    cpi r17, 31
    brsh SEE_XT_NUMBER

    ; Name begins length bytes before the length byte.
    movw r8, ZL
    sub r8, r17
    clr r18
    sbc r9, r18
    ; Check 2-byte signature before the name to reject random machine code.
    movw ZL, r8
    sbiw ZL, 2
    lpm r18, Z+
    cpi r18, 0xA5
    brne SEE_XT_NUMBER
    lpm r18, Z+
    cpi r18, 0x5A
    brne SEE_XT_NUMBER

    ; Validate all name bytes before printing anything. Forth symbols such as
    ; +, -, /, ?, *, and digits are allowed; reject controls/non-ASCII.
    movw ZL, r8
    mov r19, r17
SEE_XT_META_VALIDATE:
    lpm r18, Z+
    cpi r18, 33
    brlo SEE_XT_NUMBER
    cpi r18, 127
    brsh SEE_XT_NUMBER
    dec r19
    brne SEE_XT_META_VALIDATE

    movw XL, r8
SEE_XT_META_PRINT:
    movw ZL, XL
    lpm char, Z+
    movw XL, ZL
    ldi ZL, low(SEE_SEND_RETURN_16)
    ldi ZH, high(SEE_SEND_RETURN_16)
    jmp RADIO_CHAR_CONT
SEE_SEND_RETURN_16:
    dec r17
    brne SEE_XT_META_PRINT
    rjmp SEE_XT_DONE
SEE_XT_NUMBER:
    movw r24, r20
    jmp SEE_NUM_UNSIGNED
SEE_XT_DONE:
    movw ZL, r0
    ijmp

; Numeric output preserves r10:r13 (thread bounds and pointer).
; r1:r0 is the final continuation; r15:r14 is the remainder.
SEE_NUM_SIGNED:
    sbrs r25, 7
    rjmp SEE_NUM_UNSIGNED
    com r24
    com r25
    adiw r24, 1
    movw r14, r24
    ldi char, '-'
    ldi ZL, low(SEE_NUM_MAGNITUDE)
    ldi ZH, high(SEE_NUM_MAGNITUDE)
    jmp RADIO_CHAR_CONT
SEE_NUM_MAGNITUDE:
    movw r24, r14
SEE_NUM_UNSIGNED:
    movw r14, r24
    ldi XL, low(DEC_POWERS*2)
    ldi XH, high(DEC_POWERS*2)
    ldi r17, 5
    clr r9
SEE_NUM_DIGIT:
    movw ZL, XL
    lpm r20, Z+
    lpm r21, Z+
    movw XL, ZL
    clr r8
SEE_NUM_SUB:
    cp r14, r20
    cpc r15, r21
    brlo SEE_NUM_DIGIT_READY
    sub r14, r20
    sbc r15, r21
    inc r8
    rjmp SEE_NUM_SUB
SEE_NUM_DIGIT_READY:
    tst r8
    brne SEE_NUM_PRINT_DIGIT
    tst r9
    brne SEE_NUM_PRINT_DIGIT
    cpi r17, 1
    brne SEE_NUM_SKIP_DIGIT
SEE_NUM_PRINT_DIGIT:
    ldi r16, 1
    mov r9, r16
    mov char, r8
    subi char, -48
    ldi ZL, low(SEE_NUM_SKIP_DIGIT)
    ldi ZH, high(SEE_NUM_SKIP_DIGIT)
    jmp RADIO_CHAR_CONT
SEE_NUM_SKIP_DIGIT:
    dec r17
    brne SEE_NUM_DIGIT
    movw ZL, r0
    ijmp

MakeDef "SEE"
XT_SEE:
    jmp SEE_NEXT_NAME

.endif ; ENABLE_SEE

; UNUSED ( -- u ): bytes remaining in the configured RAM dictionary.
MakeDef "UNUSED"
XT_UNUSED:
    ldi r24, low(RAM_DICT_END)
    ldi r25, high(RAM_DICT_END)
    lds r18, ram_thread_here
    lds r19, ram_thread_here+1
    sub r24, r18
    sbc r25, r19
    cpi YH, high(data_stack+256)
    brsh UNUSED_DONE
    st Y+, r24
    st Y+, r25
UNUSED_DONE:
    jmp NEXT

MakeDef "WORDS"
XT_WORDS:
    jmp LIST_DICTIONARY_WORDS

MakeDef "MS"
XT_MS:
    jmp GPIO_MS

; EMIT ( char -- ) : transmit low 8 bits of the character via nRF24.
MakeDef "EMIT"
XT_EMIT:
    ldi r16, high(data_stack)
    cpi YL, low(data_stack)
    cpc YH, r16
    brne EMIT_HAS_ARG
    jmp WORD_UNDERFLOW_NEXT
EMIT_HAS_ARG:
    ld r25, -Y
    ld char, -Y
    ldi ZL, low(NEXT)
    ldi ZH, high(NEXT)
    jmp RADIO_CHAR_CONT

; TYPE retains the previous sequential-pop underflow behaviour.
MakeDef "TYPE"
XT_TYPE:
    ldi r16, high(data_stack)
    cpi YL, low(data_stack)
    cpc YH, r16
    breq TYPE_UNDERFLOW
    ld r15, -Y
    ld r14, -Y
    cpi YL, low(data_stack)
    cpc YH, r16
    breq TYPE_UNDERFLOW
    ld XH, -Y
    ld XL, -Y
    jmp OUT_RAM_BYTES
TYPE_UNDERFLOW:
    jmp WORD_UNDERFLOW_NEXT

; TICKS@ ( -- u ): raw free-running RTC count, nominal 1024 Hz.
; Read low byte first to latch the high byte. No counter writes.
MakeDef "TICKS@"
XT_TICKS_FETCH:
    lds r24, RTC_CNT
    lds r25, RTC_CNT+1
    jmp PUSH_CELL_NEXT

; Temporary read-only persistence diagnostic.
MakeDef "SAVE-CHECK"
XT_SAVE_CHECK:
    jmp SAVE_CHECK

MakeDef "SAVE"
XT_SAVE:
    jmp SAVE_WORD

MakeDef "ERASE-FLASH"
XT_ERASE_FLASH:
    jmp ERASE_FLASH_WORD
