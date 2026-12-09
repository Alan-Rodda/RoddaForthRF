; EXPORT -- all RAM definitions, oldest first.
; EXPORT name -- one RAM definition; colon output remains unchanged.
; Requires ENABLE_SEE=1 for SEE_PRINT_XT. No dictionary or stack mutation.
.if ENABLE_SEE
MakeDef "EXPORT"
XT_EXPORT:
    lds r16, compile_mode
    tst r16
    breq EXPORT_INTERPRETING
    jmp EXPORT_MISSING
EXPORT_INTERPRETING:
    jmp EXPORT_NEXT_NAME
EXPORT_NEXT_NAME:
    ldi r22, low(EXPORT_TOKEN_RETURN)
    ldi r23, high(EXPORT_TOKEN_RETURN)
    jmp TOKEN_NEXT_CONT
EXPORT_TOKEN_RETURN:
    brcc EXPORT_HAVE_NAME
    jmp EXPORT_ALL
EXPORT_HAVE_NAME:
    ldi r20, low(EXPORT_LOOKUP_DONE)
    ldi r21, high(EXPORT_LOOKUP_DONE)
    jmp FIND_RAM_WORD
EXPORT_LOOKUP_DONE:
    brcc EXPORT_SINGLE_FOUND
    jmp EXPORT_MISSING
EXPORT_SINGLE_FOUND:
    ; Single export uses an impossible header address as cursor sentinel.
    ldi r16, 0xFF
    sts export_cursor, r16
    sts export_cursor+1, r16
    movw r12, r24
    ldi ZL, low(EXPORT_STREAM_BEGIN_TEXT*2)
    ldi ZH, high(EXPORT_STREAM_BEGIN_TEXT*2)
    ldi r16, low(EXPORT_CONT_1)
    mov r0, r16
    ldi r16, high(EXPORT_CONT_1)
    mov r1, r16
    jmp RADIO_FLASH_CONT
EXPORT_CONT_1:
    movw r24, r12
    jmp EXPORT_WORD_OK
EXPORT_WORD_OK:
    ; r25:r24 is the trampoline XT (SRAM address, word-mapped).
    ; Locate the matching header, retaining the start of the next newer
    ; definition as the exclusive upper bound of this definition.
    movw r8, r24                ; wanted XT
    lds r10, ram_thread_here   ; end boundary low
    lds r11, ram_thread_here+1 ; end boundary high
    lds r12, ram_latest
    lds r13, ram_latest+1
EXPORT_FIND_HEADER:
    mov r18, r12
    or r18, r13
    brne EXPORT_HEADER_PRESENT
    jmp EXPORT_MISSING
EXPORT_HEADER_PRESENT:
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
    breq EXPORT_FOUND
    movw r10, r12              ; newer header bounds older body
    movw r12, r14
    rjmp EXPORT_FIND_HEADER
EXPORT_FOUND:
    movw XL, r8
    ld r18, X+
    ld r19, X+
    ldi r20, low(RAM_DOCOL)
    ldi r21, high(RAM_DOCOL)
    cp r18, r20
    cpc r19, r21
    breq EXPORT_COLON
    ldi r20, low(RAM_DOCON)
    ldi r21, high(RAM_DOCON)
    cp r18, r20
    cpc r19, r21
    brne EXPORT_NOT_CONSTANT
    jmp EXPORT_CONSTANT
EXPORT_NOT_CONSTANT:
    ldi r20, low(RAM_DOVAR)
    ldi r21, high(RAM_DOVAR)
    cp r18, r20
    cpc r19, r21
    brne EXPORT_BAD_CODE_FIELD
    jmp EXPORT_CREATED
EXPORT_BAD_CODE_FIELD:
    jmp EXPORT_MISSING
EXPORT_COLON:
    ldi r16, low(EXPORT_CONT_2)
    mov r14, r16
    ldi r16, high(EXPORT_CONT_2)
    mov r15, r16
    jmp EXPORT_HEADER
EXPORT_CONT_2:
    ; XT points to code field. Thread starts two bytes after code field.
    movw r12, r8
    ldi r16, 2
    add r12, r16
    clr r16
    adc r13, r16
    sts export_base, r12
    sts export_base+1, r13
EXPORT_CELL_LOOP:
    cp r12, r10
    cpc r13, r11
    brlo EXPORT_CELL_BODY
    jmp EXPORT_FINISH
EXPORT_CELL_BODY:
    movw r18, r12
    subi r18, low(-2)
    sbci r19, high(-2)
    cp r10, r18
    cpc r11, r19
    brsh EXPORT_CELL_COMPLETE
    jmp EXPORT_MISSING
EXPORT_CELL_COMPLETE:
    movw r24, r12
    lds r18, export_base
    lds r19, export_base+1
    sub r24, r18
    sbc r25, r19
    ldi r16, low(EXPORT_CONT_3)
    mov r0, r16
    ldi r16, high(EXPORT_CONT_3)
    mov r1, r16
    jmp SEE_NUM_UNSIGNED
EXPORT_CONT_3:
    ldi char, ' '
    ldi ZL, low(EXPORT_CONT_4)
    ldi ZH, high(EXPORT_CONT_4)
    jmp RADIO_CHAR_CONT
EXPORT_CONT_4:
    movw XL, r12
    ld r24, X+
    ld r25, X+
    movw r12, XL
    ldi r16, low(EXPORT_CONT_5)
    mov r0, r16
    ldi r16, high(EXPORT_CONT_5)
    mov r1, r16
    jmp SEE_PRINT_XT
EXPORT_CONT_5:
    movw XL, r12
    sbiw XL, 2
    ld r20, X+
    ld r21, X

    ; LIT consumes exactly one following 16-bit data cell.
    ldi r18, low(LIT_RUNTIME)
    ldi r19, high(LIT_RUNTIME)
    cp r20, r18
    cpc r21, r19
    brne EXPORT_COMPARE_NEXT_1
    jmp EXPORT_INLINE_LITERAL
EXPORT_COMPARE_NEXT_1:

    ; Both string runtime primitives consume a count cell and packed bytes.
    ldi r18, low(XT_DOT_QUOTE)
    ldi r19, high(XT_DOT_QUOTE)
    cp r20, r18
    cpc r21, r19
    brne EXPORT_COMPARE_NEXT_2
    jmp EXPORT_INLINE_STRING
EXPORT_COMPARE_NEXT_2:
    ldi r18, low(XT_S_QUOTE)
    ldi r19, high(XT_S_QUOTE)
    cp r20, r18
    cpc r21, r19
    brne EXPORT_COMPARE_NEXT_3
    jmp EXPORT_INLINE_STRING
EXPORT_COMPARE_NEXT_3:

    ; Branch runtimes have a single inline 16-bit destination cell.
    ; Compare against the actual compiled XT stubs, not their JMP targets.
    ldi r18, low(XT_BRANCH)
    ldi r19, high(XT_BRANCH)
    cp r20, r18
    cpc r21, r19
    brne EXPORT_COMPARE_NEXT_4
    jmp EXPORT_INLINE_BRANCH
EXPORT_COMPARE_NEXT_4:
    ldi r18, low(XT_0BRANCH)
    ldi r19, high(XT_0BRANCH)
    cp r20, r18
    cpc r21, r19
    brne EXPORT_COMPARE_NEXT_5
    jmp EXPORT_INLINE_BRANCH
EXPORT_COMPARE_NEXT_5:
    ldi r18, low(XT_LOOP_RUNTIME)
    ldi r19, high(XT_LOOP_RUNTIME)
    cp r20, r18
    cpc r21, r19
    brne EXPORT_COMPARE_NEXT_6
    jmp EXPORT_INLINE_BRANCH
EXPORT_COMPARE_NEXT_6:
    ldi r18, low(XT_PLUS_LOOP_RUNTIME)
    ldi r19, high(XT_PLUS_LOOP_RUNTIME)
    cp r20, r18
    cpc r21, r19
    brne EXPORT_COMPARE_NEXT_7
    jmp EXPORT_INLINE_BRANCH
EXPORT_COMPARE_NEXT_7:
    ldi r18, low(XT_QDO_RUNTIME)
    ldi r19, high(XT_QDO_RUNTIME)
    cp r20, r18
    cpc r21, r19
    brne EXPORT_COMPARE_NEXT_8
    jmp EXPORT_INLINE_BRANCH
EXPORT_COMPARE_NEXT_8:
EXPORT_CELL_SPACE:
    ldi r16, low(EXPORT_CONT_6)
    mov r0, r16
    ldi r16, high(EXPORT_CONT_6)
    mov r1, r16
    jmp EXPORT_NEWLINE
EXPORT_CONT_6:
    jmp EXPORT_CELL_LOOP

EXPORT_INLINE_LITERAL:
    ; Keep the data cell out of XT-to-name lookup.
    movw r18, r12
    subi r18, low(-2)
    sbci r19, high(-2)
    cp r10, r18
    cpc r11, r19
    brsh EXPORT_LIT_HAS_CELL
    jmp EXPORT_MISSING        ; truncated body
EXPORT_LIT_HAS_CELL:
    ldi char, ' '
    ldi ZL, low(EXPORT_CONT_7)
    ldi ZH, high(EXPORT_CONT_7)
    jmp RADIO_CHAR_CONT
EXPORT_CONT_7:
    movw XL, r12
    ld r24, X+
    ld r25, X+
    movw r12, XL
    ldi r16, low(EXPORT_CONT_8)
    mov r0, r16
    ldi r16, high(EXPORT_CONT_8)
    mov r1, r16
    jmp SEE_NUM_UNSIGNED
EXPORT_CONT_8:
    jmp EXPORT_CELL_SPACE

; Branch operands are absolute SRAM byte addresses. Display signed
; displacement in bytes from the address of the operand cell itself.
; r12:r13 points to that operand; r10:r11 bounds the definition.
EXPORT_INLINE_BRANCH:
    movw r18, r12
    subi r18, low(-2)
    sbci r19, high(-2)
    cp r10, r18
    cpc r11, r19
    brsh EXPORT_BRANCH_HAS_CELL
    jmp EXPORT_MISSING
EXPORT_BRANCH_HAS_CELL:
    ldi char, ' '
    ldi ZL, low(EXPORT_CONT_9)
    ldi ZH, high(EXPORT_CONT_9)
    jmp RADIO_CHAR_CONT
EXPORT_CONT_9:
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
    ldi r16, low(EXPORT_CONT_10)
    mov r0, r16
    ldi r16, high(EXPORT_CONT_10)
    mov r1, r16
    jmp SEE_NUM_SIGNED
EXPORT_CONT_10:
    jmp EXPORT_CELL_SPACE

EXPORT_INLINE_STRING:
    ; The next cell is the byte count, followed by ceil(count/2) cells.
    movw r18, r12
    subi r18, low(-2)
    sbci r19, high(-2)
    cp r10, r18
    cpc r11, r19
    brsh EXPORT_STRING_HAS_COUNT
    jmp EXPORT_MISSING
EXPORT_STRING_HAS_COUNT:
    movw XL, r12
    ld r8, X+                 ; length low
    ld r9, X+                 ; length high
    movw r12, XL
    ; Ensure the entire packed string is within the current definition.
    ; length <= 120 by the existing compiler, but validate here too.
    tst r9
    breq EXPORT_STRING_LEN_HIGH_OK
    jmp EXPORT_MISSING
EXPORT_STRING_LEN_HIGH_OK:
    mov r18, r8
    cpi r18, 121
    brlo EXPORT_STRING_LEN_OK
    jmp EXPORT_MISSING
EXPORT_STRING_LEN_OK:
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
    brsh EXPORT_STRING_BOUNDS_OK
    jmp EXPORT_MISSING
EXPORT_STRING_BOUNDS_OK:
    ; Numeric string bytes preserve spaces, quotes, CR/LF and NUL exactly.
    ldi char, ' '
    ldi ZL, low(EXPORT_CONT_11)
    ldi ZH, high(EXPORT_CONT_11)
    jmp RADIO_CHAR_CONT
EXPORT_CONT_11:
    mov INLINE_OFFSET, r8
    mov r24, r8
    clr r25
    ldi r16, low(EXPORT_CONT_12)
    mov r0, r16
    ldi r16, high(EXPORT_CONT_12)
    mov r1, r16
    jmp SEE_NUM_UNSIGNED
EXPORT_CONT_12:
EXPORT_STRING_CHAR:
    tst INLINE_OFFSET
    breq EXPORT_STRING_END
    ldi char, ' '
    ldi ZL, low(EXPORT_CONT_13)
    ldi ZH, high(EXPORT_CONT_13)
    jmp RADIO_CHAR_CONT
EXPORT_CONT_13:
    movw XL, r12
    ld r24, X+
    clr r25
    movw r12, XL
    ldi r16, low(EXPORT_CONT_14)
    mov r0, r16
    ldi r16, high(EXPORT_CONT_14)
    mov r1, r16
    jmp SEE_NUM_UNSIGNED
EXPORT_CONT_14:
    dec INLINE_OFFSET
    jmp EXPORT_STRING_CHAR
EXPORT_STRING_END:
    ; Round the 16-bit pointer up to an even address, including page carry.
    movw XL, r12
    sbrc XL, 0
    adiw XL, 1
    movw r12, XL
    jmp EXPORT_CELL_SPACE
EXPORT_FINISH:
    lds r16, export_cursor
    cpi r16, 0xFF
    brne EXPORT_FINISH_BULK
    lds r16, export_cursor+1
    cpi r16, 0xFF
    brne EXPORT_FINISH_BULK
    jmp EXPORT_STREAM_DONE
EXPORT_FINISH_BULK:
    jmp EXPORT_ALL_RECORD_DONE
EXPORT_MISSING:
    ldi ZL, low(EXPORT_ERROR_TEXT*2)
    ldi ZH, high(EXPORT_ERROR_TEXT*2)
    ldi r16, low(EXPORT_CONT_15)
    mov r0, r16
    ldi r16, high(EXPORT_CONT_15)
    mov r1, r16
    jmp RADIO_FLASH_CONT
EXPORT_CONT_15:
    jmp NEXT
EXPORT_NEWLINE:
    ldi char, 13
    ldi ZL, low(EXPORT_NEWLINE_LF)
    ldi ZH, high(EXPORT_NEWLINE_LF)
    jmp RADIO_CHAR_CONT
EXPORT_NEWLINE_LF:
    ldi char, 10
    movw ZL, r0
    jmp RADIO_CHAR_CONT
EXPORT_HEADER:
    ; r15:r14 is header continuation, r9:r8 is wanted XT.
    ldi ZL, low(EXPORT_BEGIN_TEXT*2)
    ldi ZH, high(EXPORT_BEGIN_TEXT*2)
    ldi r16, low(EXPORT_CONT_16)
    mov r0, r16
    ldi r16, high(EXPORT_CONT_16)
    mov r1, r16
    jmp RADIO_FLASH_CONT
EXPORT_CONT_16:
    movw XL, r12
    adiw XL, 2
    ld r17, X+
EXPORT_NAME_CHAR:
    ld char, X+
    ldi ZL, low(EXPORT_CONT_17)
    ldi ZH, high(EXPORT_CONT_17)
    jmp RADIO_CHAR_CONT
EXPORT_CONT_17:
    dec r17
    brne EXPORT_NAME_CHAR
    ldi char, 34
    ldi ZL, low(EXPORT_CONT_18)
    ldi ZH, high(EXPORT_CONT_18)
    jmp RADIO_CHAR_CONT
EXPORT_CONT_18:
    movw r0, r14
    jmp EXPORT_NEWLINE
; Iterative reverse traversal: no recursive calls and no dictionary writes.
; Each scan finds the entry whose link equals the last exported header.
; With no cursor (zero), this finds the oldest entry. Cost is O(n^2),
; bounded by the 512-byte dictionary; no Forth hardware stack usage.
EXPORT_ALL:
    clr r16
    sts export_cursor, r16
    sts export_cursor+1, r16
    ldi ZL, low(EXPORT_STREAM_BEGIN_TEXT*2)
    ldi ZH, high(EXPORT_STREAM_BEGIN_TEXT*2)
    ldi r16, low(EXPORT_CONT_19)
    mov r0, r16
    ldi r16, high(EXPORT_CONT_19)
    mov r1, r16
    jmp RADIO_FLASH_CONT
EXPORT_CONT_19:
EXPORT_ALL_NEXT:
    lds r12, ram_latest
    lds r13, ram_latest+1
    lds r10, export_cursor
    lds r11, export_cursor+1
    cp r12, r10
    cpc r13, r11
    brne EXPORT_ALL_SCAN
    jmp EXPORT_ALL_DONE
EXPORT_ALL_SCAN:
    mov r16, r12
    or r16, r13
    brne EXPORT_ALL_HAVE_HEADER
    jmp EXPORT_MISSING
EXPORT_ALL_HAVE_HEADER:
    movw XL, r12
    ld r14, X+
    ld r15, X+
    cp r14, r10
    cpc r15, r11
    breq EXPORT_ALL_SELECTED
    movw r12, r14
    rjmp EXPORT_ALL_SCAN
EXPORT_ALL_SELECTED:
    sts export_cursor, r12
    sts export_cursor+1, r13
    ; X points to the length field; step over name, pad and stored XT.
    ld r17, X+
    add XL, r17
    clr r18
    adc XH, r18
    sbrs r17, 0
    adiw XL, 1
    ld r24, X+
    ld r25, X
    jmp EXPORT_WORD_OK
EXPORT_ALL_RECORD_DONE:
    ; Separate definitions only: no leading or trailing blank line.
    lds r12, ram_latest
    lds r13, ram_latest+1
    lds r10, export_cursor
    lds r11, export_cursor+1
    cp r12, r10
    cpc r13, r11
    breq EXPORT_ALL_NO_SEPARATOR
    ldi r16, low(EXPORT_CONT_20)
    mov r0, r16
    ldi r16, high(EXPORT_CONT_20)
    mov r1, r16
    jmp EXPORT_NEWLINE
EXPORT_CONT_20:
EXPORT_ALL_NO_SEPARATOR:
    jmp EXPORT_ALL_NEXT
EXPORT_ALL_DONE:
EXPORT_STREAM_DONE:
    ldi ZL, low(EXPORT_STREAM_END_TEXT*2)
    ldi ZH, high(EXPORT_STREAM_END_TEXT*2)
    ldi r16, low(EXPORT_CONT_21)
    mov r0, r16
    ldi r16, high(EXPORT_CONT_21)
    mov r1, r16
    jmp RADIO_FLASH_CONT
EXPORT_CONT_21:
    jmp NEXT
EXPORT_STREAM_BEGIN_TEXT:
    .db "EXPORT-V2", 13, 10, 0
EXPORT_STREAM_END_TEXT:
    .db "END-EXPORT", 13, 10, 0

; Constants carry one unsigned 16-bit value, not a colon thread.
EXPORT_CONSTANT:
    movw XL, r8
    adiw XL, 4
    cp r10, XL
    cpc r11, XH
    brsh EXPORT_CONSTANT_VALID
    jmp EXPORT_MISSING
EXPORT_CONSTANT_VALID:
    ldi r16, low(EXPORT_CONT_22)
    mov r14, r16
    ldi r16, high(EXPORT_CONT_22)
    mov r15, r16
    jmp EXPORT_HEADER
EXPORT_CONT_22:
    ldi ZL, low(EXPORT_CONSTANT_TEXT*2)
    ldi ZH, high(EXPORT_CONSTANT_TEXT*2)
    ldi r16, low(EXPORT_CONT_23)
    mov r0, r16
    ldi r16, high(EXPORT_CONT_23)
    mov r1, r16
    jmp RADIO_FLASH_CONT
EXPORT_CONT_23:
    movw XL, r8
    adiw XL, 2
    ld r24, X+
    ld r25, X
    ldi r16, low(EXPORT_CONT_24)
    mov r0, r16
    ldi r16, high(EXPORT_CONT_24)
    mov r1, r16
    jmp SEE_NUM_UNSIGNED
EXPORT_CONT_24:
    ldi r16, low(EXPORT_CONT_25)
    mov r0, r16
    ldi r16, high(EXPORT_CONT_25)
    mov r1, r16
    jmp EXPORT_NEWLINE
EXPORT_CONT_25:
    jmp EXPORT_FINISH

; CREATE and VARIABLE share a runtime address; preserve their complete allocated
; storage as bytes, including any alignment byte before the next header.
EXPORT_CREATED:
    movw XL, r8
    adiw XL, 2
    cp r10, XL
    cpc r11, XH
    brsh EXPORT_CREATED_VALID
    jmp EXPORT_MISSING
EXPORT_CREATED_VALID:
    ldi r16, low(EXPORT_CONT_26)
    mov r14, r16
    ldi r16, high(EXPORT_CONT_26)
    mov r15, r16
    jmp EXPORT_HEADER
EXPORT_CONT_26:
    movw XL, r8
    adiw XL, 2
    movw r12, XL
    ldi ZL, low(EXPORT_CREATED_TEXT*2)
    ldi ZH, high(EXPORT_CREATED_TEXT*2)
    ldi r16, low(EXPORT_CONT_27)
    mov r0, r16
    ldi r16, high(EXPORT_CONT_27)
    mov r1, r16
    jmp RADIO_FLASH_CONT
EXPORT_CONT_27:
    movw r24, r10
    sub r24, r12
    sbc r25, r13
    ldi r16, low(EXPORT_CONT_28)
    mov r0, r16
    ldi r16, high(EXPORT_CONT_28)
    mov r1, r16
    jmp SEE_NUM_UNSIGNED
EXPORT_CONT_28:
    ldi r16, low(EXPORT_CONT_29)
    mov r0, r16
    ldi r16, high(EXPORT_CONT_29)
    mov r1, r16
    jmp EXPORT_NEWLINE
EXPORT_CONT_29:
EXPORT_DATA_LOOP:
    cp r12, r10
    cpc r13, r11
    brlo EXPORT_DATA_BYTE
    jmp EXPORT_FINISH
EXPORT_DATA_BYTE:
    ldi ZL, low(EXPORT_BYTE_TEXT*2)
    ldi ZH, high(EXPORT_BYTE_TEXT*2)
    ldi r16, low(EXPORT_CONT_30)
    mov r0, r16
    ldi r16, high(EXPORT_CONT_30)
    mov r1, r16
    jmp RADIO_FLASH_CONT
EXPORT_CONT_30:
    movw XL, r12
    ld r24, X+
    clr r25
    movw r12, XL
    ldi r16, low(EXPORT_CONT_31)
    mov r0, r16
    ldi r16, high(EXPORT_CONT_31)
    mov r1, r16
    jmp SEE_NUM_UNSIGNED
EXPORT_CONT_31:
    ldi r16, low(EXPORT_CONT_32)
    mov r0, r16
    ldi r16, high(EXPORT_CONT_32)
    mov r1, r16
    jmp EXPORT_NEWLINE
EXPORT_CONT_32:
    jmp EXPORT_DATA_LOOP
EXPORT_CONSTANT_TEXT:
    .db "CONSTANT ", 0
EXPORT_CREATED_TEXT:
    .db "CREATED ", 0
EXPORT_BYTE_TEXT:
    .db "BYTE ", 0

EXPORT_BEGIN_TEXT:
    .db "MakeDef ", 34, 0
EXPORT_ERROR_TEXT:
    .db "ERROR-EXPORT", 13, 10, 0
.endif
