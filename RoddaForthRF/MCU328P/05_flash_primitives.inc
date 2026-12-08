; Dedicated Flash Forth dictionary (WORD addresses).
.org FLASH_PRIMITIVES_ORG
; Linked Flash dictionary: MakeDef emits metadata immediately before AVR code.
; Links are Flash WORD addresses, 0 terminates the chain.
MakeDef "DUP"
DUP_XT:
    lds r16, stack_depth
    tst r16
    brne DUP_NONEMPTY
    call WORD_UNDERFLOW
    jmp NEXT
DUP_NONEMPTY:
    cpi r16, 128
    brlo DUP_HAS_ROOM
    call WORD_OVERFLOW
    jmp NEXT
DUP_HAS_ROOM:
    sbiw r28, 2
    ld r24, Y+
    ld r25, Y+
    call PUSH_CELL
    jmp NEXT

MakeDef "DROP"
XT_DROP:
    call POP_CELL
    brcs DROP_UNDERFLOW
    jmp NEXT

DROP_UNDERFLOW:
    call WORD_UNDERFLOW
    jmp NEXT

; SWAP ( x1 x2 -- x2 x1 )
MakeDef "SWAP"
XT_SWAP:
    lds r16, stack_depth
    cpi r16, 2
    brsh SWAP_OK
    call WORD_UNDERFLOW
    jmp NEXT
SWAP_OK:
    ; Exchange the two top cells in place; stack depth and Y unchanged.
    movw r30, r28
    sbiw r30, 4
    ld r18, Z+
    ld r19, Z+
    ld r20, Z+
    ld r21, Z+
    sbiw r30, 4
    st Z+, r20
    st Z+, r21
    st Z+, r18
    st Z+, r19
    jmp NEXT

MakeDef "OVER"
XT_OVER:
    lds r16, stack_depth
    cpi r16, 2
    brsh OVER_DEPTH_OK
    call WORD_UNDERFLOW
    jmp NEXT
OVER_DEPTH_OK:
    cpi r16, 128
    brlo OVER_OK
    call WORD_OVERFLOW
    jmp NEXT
OVER_OK:
    sbiw r28, 4                 ; Y -> x1 (low byte)
    ld r24, Y+
    ld r25, Y+
    adiw r28, 2                 ; Y -> next free
    call PUSH_CELL
    jmp NEXT

; ROT ( x1 x2 x3 -- x2 x3 x1 )
MakeDef "ROT"
XT_ROT:
    lds r16, stack_depth
    cpi r16, 3
    brsh ROT_OK
    call WORD_UNDERFLOW
    jmp NEXT
ROT_OK:
    ; Rotate three cells in place: x1 x2 x3 -> x2 x3 x1.
    movw r30, r28
    sbiw r30, 6
    ld r18, Z+
    ld r19, Z+
    ld r20, Z+
    ld r21, Z+
    ld r22, Z+
    ld r23, Z+
    sbiw r30, 6
    st Z+, r20
    st Z+, r21
    st Z+, r22
    st Z+, r23
    st Z+, r18
    st Z+, r19
    jmp NEXT

MakeDef "NIP"
XT_NIP:
    lds r16, stack_depth
    cpi r16, 2
    brsh NIP_OK
    call WORD_UNDERFLOW
    jmp NEXT
NIP_OK:
    ; Replace x1 with x2, then discard the original top cell.
    movw r30, r28
    sbiw r30, 2
    ld r18, Z+
    ld r19, Z+
    sbiw r30, 4
    st Z+, r18
    st Z+, r19
    sbiw r28, 2
    dec r16
    sts stack_depth, r16
    jmp NEXT

MakeDef "TUCK"
XT_TUCK:
    lds r16, stack_depth
    cpi r16, 2
    brsh TUCK_DEPTH_OK
    call WORD_UNDERFLOW
    jmp NEXT
TUCK_DEPTH_OK:
    cpi r16, 128
    brlo TUCK_OK
    call WORD_OVERFLOW
    jmp NEXT
TUCK_OK:
    ; x1 x2 -> x2 x1 x2, using the verified free cell above Y.
    movw r30, r28
    sbiw r30, 4
    ld r18, Z+
    ld r19, Z+
    ld r20, Z+
    ld r21, Z+
    sbiw r30, 4
    st Z+, r20
    st Z+, r21
    st Z+, r18
    st Z+, r19
    st Z+, r20
    st Z+, r21
    adiw r28, 2
    inc r16
    sts stack_depth, r16
    jmp NEXT

MakeDef "2DUP"
XT_TWO_DUP:
    lds r16, stack_depth
    cpi r16, 2
    brsh TWO_DUP_DEPTH_OK
    call WORD_UNDERFLOW
    jmp NEXT
TWO_DUP_DEPTH_OK:
    cpi r16, 127               ; needs two free cells
    brlo TWO_DUP_OK
    call WORD_OVERFLOW
    jmp NEXT
TWO_DUP_OK:
    sbiw r28, 4
    ld r12, Y+
    ld r13, Y+
    ld r14, Y+
    ld r15, Y+
    movw r24, r12
    call PUSH_CELL
    movw r24, r14
    call PUSH_CELL
    jmp NEXT

MakeDef "+"
XT_PLUS:
    lds r16, stack_depth
    cpi r16, 2
    brsh PLUS_HAS_ARGS
    call WORD_UNDERFLOW
    jmp NEXT
PLUS_HAS_ARGS:
    call POP_CELL
    movw r12, r24
    call POP_CELL
    add r24, r12
    adc r25, r13
    call PUSH_CELL
    jmp NEXT

; - ( n1 n2 -- n1-n2 ) 16-bit subtraction.
MakeDef "-"
XT_MINUS:
    lds r16, stack_depth
    cpi r16, 2
    brsh MINUS_HAS_ARGS
    call WORD_UNDERFLOW
    jmp NEXT
MINUS_HAS_ARGS:
    call POP_CELL                 ; n2
    movw r12, r24
    call POP_CELL                 ; n1
    sub r24, r12
    sbc r25, r13
    call PUSH_CELL
    jmp NEXT

; 0= ( n -- flag ) 0xFFFF if zero, else 0.
MakeDef "0="
XT_ZERO_EQUAL:
    lds r16, stack_depth
    tst r16
    brne ZERO_EQUAL_HAS_ARG
    call WORD_UNDERFLOW
    jmp NEXT
ZERO_EQUAL_HAS_ARG:
    call POP_CELL
    or r24, r25
    breq ZERO_EQUAL_TRUE
    clr r24
    clr r25
    call PUSH_CELL
    jmp NEXT
ZERO_EQUAL_TRUE:
    ldi r24, 0xFF
    ldi r25, 0xFF
    call PUSH_CELL
    jmp NEXT

; = ( n1 n2 -- flag ) true if cells are identical.
MakeDef "="
XT_EQUAL:
    lds r16, stack_depth
    cpi r16, 2
    brsh EQUAL_HAS_ARGS
    call WORD_UNDERFLOW
    jmp NEXT
EQUAL_HAS_ARGS:
    call POP_CELL                 ; n2
    movw r12, r24
    call POP_CELL                 ; n1
    cp r24, r12
    cpc r25, r13
    breq EQUAL_TRUE
    clr r24
    clr r25
    call PUSH_CELL
    jmp NEXT
EQUAL_TRUE:
    ldi r24, 0xFF
    ldi r25, 0xFF
    call PUSH_CELL
    jmp NEXT

; < ( n1 n2 -- flag ) signed 16-bit comparison.
; CP/CPC establishes signed S = N xor V, tested by BRLT.
MakeDef "<"
XT_LESS_THAN:
    lds r16, stack_depth
    cpi r16, 2
    brsh LESS_THAN_HAS_ARGS
    call WORD_UNDERFLOW
    jmp NEXT
LESS_THAN_HAS_ARGS:
    call POP_CELL                 ; n2
    movw r12, r24
    call POP_CELL                 ; n1
    cp r24, r12
    cpc r25, r13
    brlt LESS_THAN_TRUE
    clr r24
    clr r25
    call PUSH_CELL
    jmp NEXT
LESS_THAN_TRUE:
    ldi r24, 0xFF
    ldi r25, 0xFF
    call PUSH_CELL
    jmp NEXT

; . ( n -- ): print and consume one signed 16-bit cell, followed by a space.
MakeDef "."
XT_DOT:
    call POP_CELL
    brcs DOT_UNDER
    call PRINT_SIGNED
    ldi char, ' '
    call SEND_CHAR
    jmp NEXT
DOT_UNDER:
    call WORD_UNDERFLOW
    jmp NEXT

MakeDef ".S"
    ldi char, '<'
    call SEND_CHAR
    lds r24, stack_depth
    clr r25
    call PRINT_U16
    ldi char, '>'
    call SEND_CHAR
    ldi r16, low(data_stack)
    mov r10, r16
    ldi r16, high(data_stack)
    mov r11, r16
    lds r16, stack_depth
    mov r9, r16
DOTS_LOOP:
    tst r9
    breq DOTS_DONE
    ldi char, ' '
    call SEND_CHAR
    movw r30, r10
    ld r24, Z+
    ld r25, Z+
    movw r10, r30
    call PRINT_SIGNED
    dec r9
    rjmp DOTS_LOOP
DOTS_DONE:
    ldi char, 13
    call SEND_CHAR
    ldi char, 10
    call SEND_CHAR
    jmp NEXT

WORD_UNDERFLOW:
    ldi ZL, low(MSG_UNDER*2)
    ldi ZH, high(MSG_UNDER*2)
	call PRINT_FLASH
    ret

WORD_OVERFLOW:
    ldi ZL, low(MSG_OVER*2)
    ldi ZH, high(MSG_OVER*2)
    call PRINT_FLASH
    ret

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
    ; Mirrored SRAM thread IP = 0x6000..0x6FFF. Other IPs are Flash.
    ; Keep the original SRAM runtime unchanged.
    mov r18, r3
    andi r18, 0xF0
    cpi r18, 0x60
    breq DQ_RUNTIME_RAM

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
    call SEND_FLASH_BYTES
    jmp NEXT

DQ_RUNTIME_RAM:
    movw r24, r2
    lsr r25
    ror r24
.if TARGET_MCU == 328
    subi r24, low(RAM_XT_OFFSET)
    sbci r25, high(RAM_XT_OFFSET)
.endif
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
    call SEND_RAM_BYTES
    jmp NEXT

; Send r15:r14 bytes from Flash address r13:r12.
; Preserve the Flash pointer and remaining length across radio sends.
SEND_FLASH_BYTES:
    mov r18, r14
    or r18, r15
    breq SFB_DONE
SFB_NEXT:
    movw ZL, r12
    lpm char, Z+
    movw r12, ZL
    push r12
    push r13
    push r14
    push r15
    call SEND_CHAR
    pop r15
    pop r14
    pop r13
    pop r12
    movw r24, r14
    sbiw r24, 1
    movw r14, r24
    mov r18, r14
    or r18, r15
    brne SFB_NEXT
SFB_DONE:
    ret

; S" runtime: inline count and packed bytes follow this XT.
; IP is a byte address scaled by 2; SRAM address = IP/2.
    ; RuntimeName for S" (two characters): pad, marker, name, length.
    .db 0, 0xA5, 0x5A, 0x53, 0x22, 2
XT_S_QUOTE:
    movw r24, r2
    lsr r25
    ror r24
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
    movw r24, r12
    call PUSH_CELL
    brcs SQ_RUNTIME_OVERFLOW
    movw r24, r14
    call PUSH_CELL
    brcs SQ_RUNTIME_OVERFLOW
    jmp NEXT
SQ_RUNTIME_OVERFLOW:
    call WORD_OVERFLOW
    jmp NEXT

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
    call WORD_UNDERFLOW
    jmp NEXT
I_FRAME_POSSIBLE:
    sbiw XL, 4
    ld r24, X+
    ld r25, X
    call PUSH_CELL
    jmp NEXT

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
    call WORD_UNDERFLOW
    jmp NEXT
J_FRAMES_POSSIBLE:
    sbiw XL, 8
    ld r24, X+
    ld r25, X
    call PUSH_CELL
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
    call WORD_UNDERFLOW
    jmp NEXT
UNLOOP_FRAME_POSSIBLE:
    sbiw r26, 4
    movw FRP_L, r26
    jmp NEXT

; R.S is an optional diagnostic primitive. It jumps to a wrapper
; that calls the RET-based dump helper and then resumes NEXT.
; Flash dictionary name for the hard-coded RAM definition.
; Its XT enters the RAM trampoline at word address 0x3000.
MakeDef "RDOUBLE"
XT_RDOUBLE:
    ldi ZL, low(RAM_ENTRY_SLOT)
    ldi ZH, high(RAM_ENTRY_SLOT)
    jmp RAM_ENTRY_SLOT

 ; HERE ( -- addr ): next free unified RAM dictionary byte address.
; Diagnostic primitive; leaves compiler and allocation pointers unchanged.
MakeDef "HERE"
XT_HERE:
    lds r24, ram_thread_here
    lds r25, ram_thread_here+1
    call PUSH_CELL
    jmp NEXT

; ALLOT ( n -- ): advance unified HERE by n bytes.
; Reject negative sizes and allocation beyond 0x3800.
MakeDef "ALLOT"
XT_ALLOT:
    call POP_CELL
    brcs ALLOT_UNDER
    ; No negative ALLOT: it could overwrite live dictionary entries.
    sbrc r25, 7
    rjmp ALLOT_INVALID
    lds XL, ram_here
    lds XH, ram_here+1
    add XL, r24
    adc XH, r25
    cpi XH, high(RAM_DICT_END)
    brlo ALLOT_OK
    ; Restore n if allocation fails.
    call PUSH_CELL
    call WORD_OVERFLOW
    jmp NEXT
ALLOT_OK:
    sts ram_here, XL
    sts ram_here+1, XH
    sts ram_thread_here, XL
    sts ram_thread_here+1, XH
    jmp NEXT
ALLOT_INVALID:
    call PUSH_CELL
    call WORD_OVERFLOW
    jmp NEXT
ALLOT_UNDER:
    call WORD_UNDERFLOW
    jmp NEXT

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
    call POP_CELL
    brcs COMMA_UNDER
    st X+, r24
    st X+, r25
    sts ram_here, XL
    sts ram_here+1, XH
    sts ram_thread_here, XL
    sts ram_thread_here+1, XH
    jmp NEXT
COMMA_FULL:
    call WORD_OVERFLOW
    jmp NEXT
COMMA_UNDER:
    call WORD_UNDERFLOW
    jmp NEXT

; C, ( char -- ): store the low byte at HERE and advance HERE by one.
; Keep both unified dictionary pointers synchronized; reject a full dictionary.
MakeDef "C,"
XT_CCOMMA:
    lds r16, stack_depth
    tst r16
    breq CCOMMA_UNDER
    lds XL, ram_here
    lds XH, ram_here+1
    cpi XH, high(RAM_DICT_END)
    brsh CCOMMA_FULL
    call POP_CELL
    brcs CCOMMA_UNDER
    st X+, r24
    sts ram_here, XL
    sts ram_here+1, XH
    sts ram_thread_here, XL
    sts ram_thread_here+1, XH
    jmp NEXT
CCOMMA_FULL:
    call WORD_OVERFLOW
    jmp NEXT
CCOMMA_UNDER:
    call WORD_UNDERFLOW
    jmp NEXT

; @ ( addr -- x ): fetch little-endian 16-bit cell from SRAM.
MakeDef "@"
XT_FETCH:
    call POP_CELL
    brcs FETCH_UNDER
    movw XL, r24
    ld r24, X+
    ld r25, X
    call PUSH_CELL
    jmp NEXT
FETCH_UNDER:
    call WORD_UNDERFLOW
    jmp NEXT

; ! ( x addr -- ): store little-endian 16-bit cell to SRAM.
MakeDef "!"
XT_STORE:
    lds r16, stack_depth
    cpi r16, 2
    brlo STORE_UNDER
    call POP_CELL                 ; addr
    movw r12, r24
    call POP_CELL                 ; x
    movw XL, r12
    st X+, r24
    st X, r25
    jmp NEXT
STORE_UNDER:
    call WORD_UNDERFLOW
    jmp NEXT

; C@ ( c-addr -- char ): fetch unsigned byte, zero-extended.
MakeDef "C@"
XT_CFETCH:
    call POP_CELL
    brcs CFETCH_UNDER
    movw XL, r24
    ld r24, X
    clr r25
    call PUSH_CELL
    jmp NEXT
CFETCH_UNDER:
    call WORD_UNDERFLOW
    jmp NEXT

; C! ( char c-addr -- ): store low byte to SRAM.
MakeDef "C!"
XT_CSTORE:
    lds r16, stack_depth
    cpi r16, 2
    brlo CSTORE_UNDER
    call POP_CELL                 ; c-addr
    movw r12, r24
    call POP_CELL                 ; char
    movw XL, r12
    st X, r24
    jmp NEXT
CSTORE_UNDER:
    call WORD_UNDERFLOW
    jmp NEXT


; ===== Signed arithmetic (16-bit cells, double cells low first) =====
; MUL16_FULL: r25:r24 * r23:r22 -> r11:r10:r9:r8 (32-bit signed).
; Uses four 8x8 unsigned MULs and sign corrections. r1 restored to zero.
MUL16_FULL:
    push r3                   ; preserve register-resident Forth IP
    mov r14, r25                ; original sign bytes (r4:r5 reserved for FRP)
    mov r15, r23
    mul r24, r22
    movw r8, r0
    clr r10
    clr r11
    mul r25, r22
    add r9, r0
    adc r10, r1
    clr r3
    adc r11, r3
    mul r24, r23
    add r9, r0
    adc r10, r1
    adc r11, r3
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
    pop r3
    ret

; DIV32_16: signed 32-bit r11:r10:r9:r8 divided by signed 16-bit r7:r6.
; Result: quotient r11:r10:r9:r8, remainder r13:r12 (signed, follows dividend).
; Carry set on zero divisor or quotient outside signed 16-bit range.
; Uses unsigned 32-bit restoring division, 32 iterations.
DIV32_16:
    push r2                   ; preserve Forth IP across division
    push r3
    mov r2, r11                ; dividend sign
    mov r3, r7                 ; divisor sign
    mov r16, r6
    or r16, r7
    brne DIV_DIVISOR_OK
    jmp DIV_BAD
DIV_DIVISOR_OK:
    sbrs r11, 7
    rjmp DIV_NUM_POS
    com r8
    com r9
    com r10
    com r11
    ldi r16, 1
    add r8, r16
    clr r16
    adc r9, r16
    adc r10, r16
    adc r11, r16
DIV_NUM_POS:
    sbrs r7, 7
    rjmp DIV_DEN_POS
    com r6
    com r7
    ldi r16, 1
    add r6, r16
    clr r16
    adc r7, r16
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
    cp r12, r6
    cpc r13, r7
    brlo DIV_NO_SUB
DIV_SUB:
    sub r12, r6
    sbc r13, r7
    clr r16
    sbc r14, r16
    sbc r15, r16
    ldi r16, 1
    or r8, r16                ; quotient low bit
DIV_NO_SUB:
    dec r17
    brne DIV_BIT
    ; sign quotient = dividend xor divisor
    mov r16, r2
    eor r16, r3
    sbrs r16, 7
    rjmp DIV_QUOT_POS
    com r8
    com r9
    com r10
    com r11
    ldi r16, 1
    add r8, r16
    clr r16
    adc r9, r16
    adc r10, r16
    adc r11, r16
DIV_QUOT_POS:
    sbrs r2, 7
    rjmp DIV_REM_POS
    com r12
    com r13
    ldi r16, 1
    add r12, r16
    clr r16
    adc r13, r16
DIV_REM_POS:
    ; signed 16-bit quotient must be sign extension of low word
    mov r16, r9
    lsl r16
    sbc r16, r16               ; 0x00 if positive, 0xff if negative
    cp r10, r16
    brne DIV_BAD
    cp r11, r16
    brne DIV_BAD
    clc
    pop r3
    pop r2
    ret
DIV_BAD:
    sec
    pop r3
    pop r2
    ret

; Common /MOD calculation from two cells, signed division truncated toward zero.
; Caller checks depth >= 2. Returns quotient r9:r8, remainder r13:r12.
DIV_TWO_CELLS:
    call POP_CELL               ; divisor
    movw r6, r24
    call POP_CELL               ; dividend
    movw r8, r24
    mov r10, r25
    lsl r10
    sbc r10, r10               ; sign extension
    mov r11, r10
    rjmp DIV32_16

; /MOD ( n1 n2 -- rem quot ) signed, truncate toward zero.
MakeDef "/MOD"
XT_SLASH_MOD:
    lds r16, stack_depth
    cpi r16, 2
    brsh ARITH_SKIP_1
    jmp DIVMOD_UNDER
ARITH_SKIP_1:
    call DIV_TWO_CELLS
    brcc ARITH_SKIP_2
    jmp DIV_ARITH_ERROR
ARITH_SKIP_2:
    movw r24, r12
    call PUSH_CELL
    movw r24, r8
    call PUSH_CELL
    jmp NEXT
DIVMOD_UNDER:
    call WORD_UNDERFLOW
    jmp NEXT

; / ( n1 n2 -- quot )
MakeDef "/"
XT_SLASH:
    lds r16, stack_depth
    cpi r16, 2
    brsh ARITH_SKIP_3
    jmp DIVMOD_UNDER
ARITH_SKIP_3:
    call DIV_TWO_CELLS
    brcc ARITH_SKIP_4
    jmp DIV_ARITH_ERROR
ARITH_SKIP_4:
    movw r24, r8
    call PUSH_CELL
    jmp NEXT

; MOD ( n1 n2 -- rem )
MakeDef "MOD"
XT_MOD:
    lds r16, stack_depth
    cpi r16, 2
    brsh ARITH_SKIP_5
    jmp DIVMOD_UNDER
ARITH_SKIP_5:
    call DIV_TWO_CELLS
    brcc ARITH_SKIP_6
    jmp DIV_ARITH_ERROR
ARITH_SKIP_6:
    movw r24, r12
    call PUSH_CELL
    jmp NEXT

; M* ( n1 n2 -- d ) full signed 32-bit product, low cell then high cell.
MakeDef "M*"
XT_MSTAR:
    lds r16, stack_depth
    cpi r16, 2
    brsh ARITH_SKIP_7
    jmp DIVMOD_UNDER
ARITH_SKIP_7:
    call POP_CELL
    movw r22, r24
    call POP_CELL
    call MUL16_FULL
    movw r24, r8
    call PUSH_CELL
    movw r24, r10
    call PUSH_CELL
    jmp NEXT

; * ( n1 n2 -- n3 ) low 16 bits of product.
MakeDef "*"
XT_STAR:
    lds r16, stack_depth
    cpi r16, 2
    brsh ARITH_SKIP_8
    jmp DIVMOD_UNDER
ARITH_SKIP_8:
    call POP_CELL
    movw r22, r24
    call POP_CELL
    call MUL16_FULL
    movw r24, r8
    call PUSH_CELL
    jmp NEXT

; */ ( n1 n2 n3 -- quot ), full 32-bit intermediate.
MakeDef "*/"
XT_STAR_SLASH:
    lds r16, stack_depth
    cpi r16, 3
    brsh ARITH_SKIP_9
    jmp DIVMOD_UNDER
ARITH_SKIP_9:
    call POP_CELL
    movw r6, r24
    call POP_CELL
    movw r22, r24
    call POP_CELL
    call MUL16_FULL
    call DIV32_16
    brcc ARITH_SKIP_10
    jmp DIV_ARITH_ERROR
ARITH_SKIP_10:
    movw r24, r8
    call PUSH_CELL
    jmp NEXT

; */MOD ( n1 n2 n3 -- rem quot ), full 32-bit intermediate.
MakeDef "*/MOD"
XT_STAR_SLASH_MOD:
    lds r16, stack_depth
    cpi r16, 3
    brsh ARITH_SKIP_11
    jmp DIVMOD_UNDER
ARITH_SKIP_11:
    call POP_CELL
    movw r6, r24
    call POP_CELL
    movw r22, r24
    call POP_CELL
    call MUL16_FULL
    call DIV32_16
    brcc ARITH_SKIP_12
    jmp DIV_ARITH_ERROR
ARITH_SKIP_12:
    movw r24, r12
    call PUSH_CELL
    movw r24, r8
    call PUSH_CELL
    jmp NEXT

DIV_ARITH_ERROR:
    ; Divide-by-zero or quotient overflow: report via existing error path.
    ; Inputs have already been consumed; no result pushed.
    call WORD_OVERFLOW
    jmp NEXT

MakeDef "R.S"
XT_RDOTS:
    call DUMP_RETURN_STACK
    jmp NEXT


 ; GPIO words (port 0..5, bit 0..7); reserved nRF24 pins rejected.
; Each primitive explicitly dispatches NEXT. GPIO helpers return with RET.
MakeDef "PIN-OUTPUT"
XT_PIN_OUTPUT:
    ldi r20, 1
    call GPIO_WRITE
    brcc PIN_OUTPUT_DONE
    call GPIO_INVALID
PIN_OUTPUT_DONE:
    jmp NEXT

MakeDef "PIN-INPUT"
XT_PIN_INPUT:
    ldi r20, 2
    call GPIO_WRITE
    brcc PIN_INPUT_DONE
    call GPIO_INVALID
PIN_INPUT_DONE:
    jmp NEXT

MakeDef "PIN-HIGH"
XT_PIN_HIGH:
    ldi r20, 5
    call GPIO_WRITE
    brcc PIN_HIGH_DONE
    call GPIO_INVALID
PIN_HIGH_DONE:
    jmp NEXT

MakeDef "PIN-LOW"
XT_PIN_LOW:
    ldi r20, 6
    call GPIO_WRITE
    brcc PIN_LOW_DONE
    call GPIO_INVALID
PIN_LOW_DONE:
    jmp NEXT

MakeDef "PIN-TOGGLE"
XT_PIN_TOGGLE:
    ldi r20, 7
    call GPIO_WRITE
    brcc PIN_TOGGLE_DONE
    call GPIO_INVALID
PIN_TOGGLE_DONE:
    jmp NEXT

MakeDef "PIN@"
XT_PIN_READ:
    call GPIO_GET_PIN
    brcc PIN_READ_VALID
    call GPIO_INVALID
    jmp NEXT
PIN_READ_VALID:
.if TARGET_MCU == 328
    ; X already points to PINx on ATmega328P.
.else
    adiw XL, 8                 ; IN on ATmega4809
.endif
    ld r19, X
    and r19, r18
    breq PIN_READ_ZERO
    ldi r24, 0xFF
    ldi r25, 0xFF
    rjmp PIN_READ_PUSH
PIN_READ_ZERO:
    clr r24
    clr r25
PIN_READ_PUSH:
    call PUSH_CELL
    jmp NEXT

MakeDef "PIN-OUTPUT?"
XT_PIN_DIRECTION:
    call GPIO_GET_PIN
    brcc PIN_DIRECTION_VALID
    call GPIO_INVALID
    jmp NEXT
PIN_DIRECTION_VALID:
.if TARGET_MCU == 328
    adiw XL, 1                 ; DDRx = PINx + 1
.endif
    ld r19, X                  ; DIR / DDR
    and r19, r18
    breq PIN_DIRECTION_ZERO
    ldi r24, 0xFF
    ldi r25, 0xFF
    rjmp PIN_DIRECTION_PUSH
PIN_DIRECTION_ZERO:
    clr r24
    clr r25
PIN_DIRECTION_PUSH:
    call PUSH_CELL
    jmp NEXT

; v0.7f: SEE RAM and generic Flash colon threads, including inline operands.
; SEE name -- show RAM colon threads and generic Flash colon threads.
; Unrecognised cells print as unsigned decimal. Inline literals and
; strings are decoded; branch operands print signed relative byte offsets.
; SEE is intended for interpret mode: SEE NAME.
.if ENABLE_SEE
SEE_NEXT_NAME:
    call TOKEN_NEXT
    brcc SEE_TOKEN_OK
    jmp SEE_MISSING
SEE_TOKEN_OK:
    call FIND_RAM_WORD
    brcs SEE_WORD_OK_SKIP
    jmp SEE_WORD_OK
SEE_WORD_OK_SKIP:
    ; The normal interpreter searches Flash after RAM. SEE must too.
    call FIND_FLASH_WORD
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
    call SEE_PRINT_XT
    jmp SEE_FINISH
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
    movw r6, r24
    call SEE_PRINT_XT
    ; Flash inline operands. r12:r13 is the next Flash BYTE address.
    ; r10 is a 32-token safety budget (not a byte count).
    ldi r18, low(LIT_RUNTIME)
    ldi r19, high(LIT_RUNTIME)
    cp r6, r18
    cpc r7, r19
    brne SEE_F_CHECK_STRING1
    jmp SEE_F_LITERAL
SEE_F_CHECK_STRING1:
    ldi r18, low(XT_DOT_QUOTE)
    ldi r19, high(XT_DOT_QUOTE)
    cp r6, r18
    cpc r7, r19
    brne SEE_F_CHECK_STRING2
    jmp SEE_F_STRING
SEE_F_CHECK_STRING2:
    ldi r18, low(XT_S_QUOTE)
    ldi r19, high(XT_S_QUOTE)
    cp r6, r18
    cpc r7, r19
    brne SEE_F_CHECK_BRANCH1
    jmp SEE_F_STRING
SEE_F_CHECK_BRANCH1:
    ldi r18, low(XT_BRANCH)
    ldi r19, high(XT_BRANCH)
    cp r6, r18
    cpc r7, r19
    brne SEE_F_CHECK_BRANCH2
    jmp SEE_F_BRANCH
SEE_F_CHECK_BRANCH2:
    ldi r18, low(XT_0BRANCH)
    ldi r19, high(XT_0BRANCH)
    cp r6, r18
    cpc r7, r19
    brne SEE_F_CHECK_BRANCH3
    jmp SEE_F_BRANCH
SEE_F_CHECK_BRANCH3:
    ldi r18, low(XT_QDO_RUNTIME)
    ldi r19, high(XT_QDO_RUNTIME)
    cp r6, r18
    cpc r7, r19
    brne SEE_F_CHECK_BRANCH4
    jmp SEE_F_BRANCH
SEE_F_CHECK_BRANCH4:
    ldi r18, low(XT_LOOP_RUNTIME)
    ldi r19, high(XT_LOOP_RUNTIME)
    cp r6, r18
    cpc r7, r19
    brne SEE_F_CHECK_BRANCH5
    jmp SEE_F_BRANCH
SEE_F_CHECK_BRANCH5:
    ldi r18, low(XT_PLUS_LOOP_RUNTIME)
    ldi r19, high(XT_PLUS_LOOP_RUNTIME)
    cp r6, r18
    cpc r7, r19
    brne SEE_FLASH_CHECK_EXIT
    jmp SEE_F_BRANCH

SEE_F_LITERAL:
    ldi char, ' '
    call SEND_CHAR
    movw ZL, r12
    lpm r24, Z+
    lpm r25, Z+
    movw r12, ZL
    call PRINT_U16
    jmp SEE_FLASH_CHECK_EXIT

SEE_F_BRANCH:
    ; Print the inline operand as stored, unsigned. Flash branches
    ; have no compiler support yet, so do not assume target units.
    ldi char, ' '
    call SEND_CHAR
    movw ZL, r12
    lpm r24, Z+
    lpm r25, Z+
    movw r12, ZL
    call PRINT_U16
    jmp SEE_FLASH_CHECK_EXIT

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
    call SEND_CHAR
SEE_F_STR_CHAR:
    tst r8
    breq SEE_F_STR_END
    movw ZL, r12
    lpm char, Z+
    movw r12, ZL
    push r8
    call SEND_CHAR
    pop r8
    dec r8
    jmp SEE_F_STR_CHAR
SEE_F_STR_END:
    sbrc r12, 0
    inc r12
    ldi char, '"'
    call SEND_CHAR
    jmp SEE_FLASH_CHECK_EXIT

SEE_FLASH_CHECK_EXIT:
    ldi r18, low(XT_EXIT)
    ldi r19, high(XT_EXIT)
    cp r6, r18
    cpc r7, r19
    brne SEE_FLASH_MORE
    jmp SEE_FINISH
SEE_FLASH_MORE:
    ldi char, ' '
    call SEND_CHAR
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
    ; XT points to marker. Thread starts two bytes after marker.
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
    movw r6, r24               ; retain XT for inline operand decoding
    call SEE_PRINT_XT

    ; LIT consumes exactly one following 16-bit data cell.
    ldi r18, low(LIT_RUNTIME)
    ldi r19, high(LIT_RUNTIME)
    cp r6, r18
    cpc r7, r19
    brne SEE_COMPARE_NEXT_1
    jmp SEE_INLINE_LITERAL
SEE_COMPARE_NEXT_1:

    ; Both string runtime primitives consume a count cell and packed bytes.
    ldi r18, low(XT_DOT_QUOTE)
    ldi r19, high(XT_DOT_QUOTE)
    cp r6, r18
    cpc r7, r19
    brne SEE_COMPARE_NEXT_2
    jmp SEE_INLINE_STRING
SEE_COMPARE_NEXT_2:
    ldi r18, low(XT_S_QUOTE)
    ldi r19, high(XT_S_QUOTE)
    cp r6, r18
    cpc r7, r19
    brne SEE_COMPARE_NEXT_3
    jmp SEE_INLINE_STRING
SEE_COMPARE_NEXT_3:

    ; Branch runtimes have a single inline 16-bit destination cell.
    ; Compare against the actual compiled XT stubs, not their JMP targets.
    ldi r18, low(XT_BRANCH)
    ldi r19, high(XT_BRANCH)
    cp r6, r18
    cpc r7, r19
    brne SEE_COMPARE_NEXT_4
    jmp SEE_INLINE_BRANCH
SEE_COMPARE_NEXT_4:
    ldi r18, low(XT_0BRANCH)
    ldi r19, high(XT_0BRANCH)
    cp r6, r18
    cpc r7, r19
    brne SEE_COMPARE_NEXT_5
    jmp SEE_INLINE_BRANCH
SEE_COMPARE_NEXT_5:
    ldi r18, low(XT_LOOP_RUNTIME)
    ldi r19, high(XT_LOOP_RUNTIME)
    cp r6, r18
    cpc r7, r19
    brne SEE_COMPARE_NEXT_6
    jmp SEE_INLINE_BRANCH
SEE_COMPARE_NEXT_6:
    ldi r18, low(XT_PLUS_LOOP_RUNTIME)
    ldi r19, high(XT_PLUS_LOOP_RUNTIME)
    cp r6, r18
    cpc r7, r19
    brne SEE_COMPARE_NEXT_7
    jmp SEE_INLINE_BRANCH
SEE_COMPARE_NEXT_7:
    ldi r18, low(XT_QDO_RUNTIME)
    ldi r19, high(XT_QDO_RUNTIME)
    cp r6, r18
    cpc r7, r19
    brne SEE_COMPARE_NEXT_8
    jmp SEE_INLINE_BRANCH
SEE_COMPARE_NEXT_8:
SEE_CELL_SPACE:
    ldi char, ' '
    call SEND_CHAR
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
    call SEND_CHAR
    movw XL, r12
    ld r24, X+
    ld r25, X+
    movw r12, XL
    call PRINT_U16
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
    call SEND_CHAR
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
    call PRINT_SIGNED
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
    call SEND_CHAR
    ; Print characters directly. The runtime name already includes the
    ; opening quote, so only the closing quote is emitted here.
SEE_STRING_CHAR:
    tst r8
    breq SEE_STRING_END
    movw XL, r12
    ld char, X+
    movw r12, XL
    push r8
    push r9
    call SEND_CHAR
    pop r9
    pop r8
    dec r8
    jmp SEE_STRING_CHAR
SEE_STRING_END:
    ; Skip padding when length was odd.
    sbrc r12, 0
    inc r12
    ldi char, '"'
    call SEND_CHAR
    jmp SEE_CELL_SPACE
SEE_FINISH:
    ldi char, 13
    call SEND_CHAR
    ldi char, 10
    call SEND_CHAR
    ret
SEE_MISSING:
    ldi char, '?'
    call SEND_CHAR
    ldi char, 13
    call SEND_CHAR
    ldi char, 10
    call SEND_CHAR
    ret

; SEE_PRINT_XT: resolve r25:r24 against linked RAM and Flash headers.
; Preserves SEE's current thread pointer (r13:r12) and end (r11:r10).
; Unmatched cells are printed as unsigned decimal, as in v0.6f.
SEE_PRINT_XT:
    movw r6, r24                ; desired XT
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
    cp r24, r6
    cpc r25, r7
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
    push XL
    push XH
    push r17
    call SEND_CHAR
    pop r17
    pop XH
    pop XL
    dec r17
    rjmp SEE_XT_RAM_PRINT

SEE_XT_FLASH_START:
    ldi r16, low(FLASH_LAST_HEADER)
    mov r8, r16
    ldi r16, high(FLASH_LAST_HEADER)
    mov r9, r16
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
    cp ZL, r6
    cpc ZH, r7
    breq SEE_XT_FLASH_MATCH
    movw r8, r14
    rjmp SEE_XT_FLASH_NEXT
SEE_XT_FLASH_MATCH:
    movw ZL, r8
    lsl ZL
    rol ZH
    adiw ZL, 2                 ; name length field
    lpm r17, Z+
SEE_XT_FLASH_PRINT:
    tst r17
    brne SEE_XT_DONE_SKIP
	jmp SEE_XT_DONE
SEE_XT_DONE_SKIP:
    lpm char, Z+
    push ZL
    push ZH
    push r17
    call SEND_CHAR
    pop r17
    pop ZH
    pop ZL
    dec r17
    rjmp SEE_XT_FLASH_PRINT
SEE_XT_UNKNOWN:
    ; No linked dictionary entry: inspect optional name metadata immediately
    ; preceding the existing Flash runtime XT (no extra dispatch/jump).
    ; Avoid interpreting inline numbers or RAM trampoline XTs as Flash text.
    ; Reject a zero XT and the reserved 0x3000..0x37FF trampoline.
    ; Ordinary Flash routines (including LIT_RUNTIME) can be below 0x3800.
    mov r18, r6
    or r18, r7
    brne SEE_XT_CHECK_TRAMPOLINE
    jmp SEE_XT_NUMBER
SEE_XT_CHECK_TRAMPOLINE:
    mov r18, r7
    andi r18, 0xF8
    cpi r18, 0x30
    brne SEE_XT_METADATA
    jmp SEE_XT_NUMBER
SEE_XT_METADATA:

    ; r7:r6 is a Flash WORD address. Convert to byte address and step back.
    movw ZL, r6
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

    movw ZL, r8
SEE_XT_META_PRINT:
    lpm char, Z+
    push ZL
    push ZH
    push r17
    call SEND_CHAR
    pop r17
    pop ZH
    pop ZL
    dec r17
    brne SEE_XT_META_PRINT
    rjmp SEE_XT_DONE
SEE_XT_NUMBER:
    movw r24, r6
    call PRINT_U16
SEE_XT_DONE:
    ret

MakeDef "SEE"
XT_SEE:
    call SEE_NEXT_NAME
    jmp NEXT

.endif ; ENABLE_SEE

; UNUSED ( -- u ): bytes remaining in the 0x3000..0x37FF RAM dictionary.
MakeDef "UNUSED"
XT_UNUSED:
    ldi r24, low(RAM_DICT_END)
    ldi r25, high(RAM_DICT_END)
    lds r18, ram_thread_here
    lds r19, ram_thread_here+1
    sub r24, r18
    sbc r25, r19
    call PUSH_CELL
    jmp NEXT

MakeDef "WORDS"
XT_WORDS:
    call LIST_DICTIONARY_WORDS
    jmp NEXT

MakeDef "MS"
XT_MS:
    call GPIO_MS
    brcc MS_DONE
    call WORD_UNDERFLOW
MS_DONE:
    jmp NEXT

; EMIT ( char -- ) : transmit low 8 bits of the character via nRF24.
MakeDef "EMIT"
XT_EMIT:
    call POP_CELL
    brcs EMIT_UNDERFLOW
    mov char, r24
    call SEND_CHAR
    jmp NEXT
EMIT_UNDERFLOW:
    call WORD_UNDERFLOW
    jmp NEXT

 ; TYPE ( c-addr u -- ) sends u bytes from SRAM.
MakeDef "TYPE"
XT_TYPE:
    call POP_CELL
    brcs TYPE_UNDERFLOW
    movw r14, r24
    call POP_CELL
    brcs TYPE_UNDERFLOW
    movw XL, r24
    call SEND_RAM_BYTES
    jmp NEXT
TYPE_UNDERFLOW:
    call WORD_UNDERFLOW
    jmp NEXT


; v0.8q: includes 06_flash_colon_definitions.inc immediately after.
