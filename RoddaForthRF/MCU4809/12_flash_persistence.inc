; Stage 2: discover downward-growing native Flash dictionary.
; No NVM writes. Z and r16-r19 clobbered.
INIT_FLASH_DICTIONARY:
    ldi r16, low(FLASH_LAST_HEADER)
    sts flash_latest, r16
    ldi r16, high(FLASH_LAST_HEADER)
    sts flash_latest+1, r16
    ldi r16, low(FLASH_DICT_END)
    sts flash_here, r16
    ldi r16, high(FLASH_DICT_END)
    sts flash_here+1, r16
    ldi ZL, low(FLASH_DICT_BASE)
    ldi ZH, high(FLASH_DICT_BASE)
FLASH_DISCOVER_SCAN:
    cpi ZH, high(FLASH_DICT_END)
    breq FLASH_DISCOVER_DONE
    lpm r16, Z+
    lpm r17, Z+
    and r16, r17
    cpi r16, 0xFF
    breq FLASH_DISCOVER_SCAN
    sbiw ZL, 2
    ; Preserve candidate byte address in r19:r18.
    movw r18, ZL
FLASH_DISCOVER_LINK:
    ; Validate strictly increasing links within saved region,
    ; ending at the known permanent dictionary head.
    cpi ZH, high(FLASH_DICT_END-1)
    brne FLASH_DISCOVER_NAME
    cpi ZL, low(FLASH_DICT_END-8)
    brsh FLASH_DISCOVER_DONE
FLASH_DISCOVER_NAME:
    adiw ZL, 2
    lpm r16, Z ; name length
    tst r16
    breq FLASH_DISCOVER_DONE
    cpi r16, 16
    brsh FLASH_DISCOVER_DONE
    sbiw ZL, 2
    lpm r16, Z+
    lpm r17, Z
    sbiw ZL, 1
    cpi r16, low(FLASH_LAST_HEADER)
    brne FLASH_DISCOVER_MORE
    cpi r17, high(FLASH_LAST_HEADER)
    breq FLASH_DISCOVER_ACCEPT
FLASH_DISCOVER_MORE:
    ; Reject word addresses outside persistent region before doubling.
    cpi r17, high(FLASH_DICT_END/2)
    brsh FLASH_DISCOVER_DONE
    lsl r16
    rol r17
    cp ZL, r16
    cpc ZH, r17
    brsh FLASH_DISCOVER_DONE
    movw ZL, r16
    rjmp FLASH_DISCOVER_LINK
FLASH_DISCOVER_ACCEPT:
    sts flash_here, r18
    sts flash_here+1, r19
    lsr r19
    ror r18
    sts flash_latest, r18
    sts flash_latest+1, r19
FLASH_DISCOVER_DONE:
    ret

; Stage 3: read-only SAVE preflight for colon definitions.
; ( -- count bytes proposed-byte-address flag )
; Failure returns four zero cells. Requires four free result cells.
SAVE_CHECK:
    ldi r16, high(data_stack+248)
    cp YH, r16
    brlo SC_ROOM
    brne SC_OVERFLOW
    cpi YL, low(data_stack+248)
    brlo SC_ROOM
    breq SC_ROOM
SC_OVERFLOW:
    jmp WORD_OVERFLOW_NEXT
SC_ROOM:
    call SAVE_PREFLIGHT
    rjmp SC_RESULT

; Shared read-only preflight. Returns count, bytes, address, flag.
SAVE_PREFLIGHT:
    clr r20
    clr r21
    clr r24
    clr r25
    lds r22, ram_here
    lds r23, ram_here+1
    lds XL, ram_latest
    lds XH, ram_latest+1
    ; Round final SRAM extent to a word boundary.
    sbrs r22, 0
    rjmp SC_END_ALIGNED
    subi r22, 0xFF
    sbci r23, 0xFF
SC_END_ALIGNED:
    ldi r16, low(RAM_DICT_END)
    ldi r17, high(RAM_DICT_END)
    cp r16, r22
    cpc r17, r23
    brsh SC_LOOP
    rjmp SC_FAIL
SC_LOOP:
    mov r16, XL
    or r16, XH
    brne SC_HEADER
    rjmp SC_PLAN
SC_HEADER:
    sbrc XL, 0
    rjmp SC_FAIL
    cpi XH, high(RAM_DICT_BASE)
    brsh SC_PASS_1
    rjmp SC_FAIL
SC_PASS_1:
    cp XL, r22
    cpc XH, r23
    brlo SC_PASS_2
    rjmp SC_FAIL
SC_PASS_2:
    ; Extent must include at least a minimal colon definition.
    movw r18, r22
    sub r18, XL
    sbc r19, XH
    tst r19
    brne SC_SIZE_OK
    cpi r18, 10
    brsh SC_PASS_3
    rjmp SC_FAIL
SC_PASS_3:
SC_SIZE_OK:
    add r24, r18
    adc r25, r19
    ; Name length determines location of stored XT and RAM code field.
    movw ZL, XL
    adiw ZL, 2
    ld r16, Z
    tst r16
    brne SC_PASS_4
    rjmp SC_FAIL
SC_PASS_4:
    cpi r16, 16
    brlo SC_PASS_5
    rjmp SC_FAIL
SC_PASS_5:
    ldi r17, 5
    add r17, r16
    sbrs r16, 0
    inc r17
    ; Require header, code field and EXIT within this extent.
    subi r17, -4
    tst r19
    brne SC_FIELD_OK
    cp r18, r17
    brsh SC_PASS_6
    rjmp SC_FAIL
SC_PASS_6:
SC_FIELD_OK:
    subi r17, 4
    movw ZL, XL
    add ZL, r17
    adc ZH, ZERO
    ld r16, Z+
    ld r17, Z
    cpi r16, low(RAM_DOCOL)
    breq SC_PASS_7
    rjmp SC_FAIL
SC_PASS_7:
    cpi r17, high(RAM_DOCOL)
    breq SC_PASS_8
    rjmp SC_FAIL
SC_PASS_8:
    inc r20
    ; One temporary header cell per definition must fit above Y.
    mov r16, r20
    clr r17
    lsl r16
    rol r17
    movw ZL, YL
    add ZL, r16
    adc ZH, r17
    cpi r20, 129
    brlo SC_PASS_9
    rjmp SC_FAIL
SC_PASS_9:
    cpi ZH, high(data_stack+256)
    brlo SC_LINK
    breq SC_PASS_10
    rjmp SC_FAIL
SC_PASS_10:
    tst ZL
    breq SC_PASS_11
    rjmp SC_FAIL
SC_PASS_11:
SC_LINK:
    movw r22, XL
    ld r16, X+
    ld r17, X
    movw XL, r16
    rjmp SC_LOOP
SC_PLAN:
    lds r22, flash_here
    lds r23, flash_here+1
    ldi r16, low(FLASH_DICT_END)
    ldi r17, high(FLASH_DICT_END)
    cp r16, r22
    cpc r17, r23
    brlo SC_FAIL
    cpi r23, high(FLASH_DICT_BASE)
    brlo SC_FAIL
    ; Start each nonempty SAVE below previously programmed pages.
    tst r20
    breq SC_SUCCESS
    andi r22, 0x80
    sub r22, r24
    sbc r23, r25
    brcc SC_PASS_12
    rjmp SC_FAIL
SC_PASS_12:
    cpi r23, high(FLASH_DICT_BASE)
    brsh SC_PASS_13
    rjmp SC_FAIL
SC_PASS_13:
SC_SUCCESS:
    ldi r18, 0xFF
    ldi r19, 0xFF
    ret
SC_FAIL:
    clr r20
    clr r21
    clr r24
    clr r25
    clr r22
    clr r23
    clr r18
    clr r19
    ret
SC_RESULT:
    st Y+, r20
    st Y+, r21
    st Y+, r24
    st Y+, r25
    st Y+, r22
    st Y+, r23
    st Y+, r18
    st Y+, r19
    jmp NEXT

; Internal converter: validated preflight registers and index in r16.
CV_CONVERT_INDEX:
    sts save_convert_base, r22
    sts save_convert_base+1, r23
    movw r20, r22
    lds XL, ram_latest
    lds XH, ram_latest+1
    lds r24, ram_here
    lds r25, ram_here+1
    sbrc r24, 0
    adiw r24, 1
CV_SELECT:
    sub r24, XL
    sbc r25, XH
    tst r16
    breq CV_SELECTED
    add r20, r24
    adc r21, r25
    movw r24, XL
    ld r18, X+
    ld r19, X
    movw XL, r18
    dec r16
    rjmp CV_SELECT
CV_SELECTED:
    movw r14, r24             ; size
    movw r18, r20
    sub r18, XL
    sbc r19, XH
    sts save_convert_delta, r18
    sts save_convert_delta+1, r19
    movw r10, XL
    add r10, r24
    adc r11, r25              ; source end
    movw ZL, r20
    ld r18, X+
    ld r19, X+
    or r18, r19
    breq CV_PERMANENT
    add r20, r24
    adc r21, r25
    lsr r21
    ror r20
    rjmp CV_LINK
CV_PERMANENT:
    lds r20, flash_latest
    lds r21, flash_latest+1
CV_LINK:
    push r18
    mov r18, r20
    call CV_OUTPUT_BYTE
    pop r18
    push r18
    mov r18, r21
    call CV_OUTPUT_BYTE
    pop r18
    ld r16, X+
    push r18
    mov r18, r16
    call CV_OUTPUT_BYTE
    pop r18
    mov r17, r16
    sbrs r16, 0
    inc r17                   ; name plus padding
CV_NAME:
    ld r18, X+
    push r18
    mov r18, r18
    call CV_OUTPUT_BYTE
    pop r18
    dec r17
    brne CV_NAME
    adiw XL, 4                ; skip stored RAM XT and RAM code field
    sts save_convert_body, XL
    sts save_convert_body+1, XH
    ldi r18, 0x0C             ; JMP opcode, target below 64K words
    push r18
    mov r18, r18
    call CV_OUTPUT_BYTE
    pop r18
    ldi r18, 0x94
    push r18
    mov r18, r18
    call CV_OUTPUT_BYTE
    pop r18
    ldi r18, low(DOCOL)
    push r18
    mov r18, r18
    call CV_OUTPUT_BYTE
    pop r18
    ldi r18, high(DOCOL)
    push r18
    mov r18, r18
    call CV_OUTPUT_BYTE
    pop r18
    movw r12, ZL              ; destination cursor
CV_TOKEN:
    cp XL, r10
    cpc XH, r11
    brlo CV_READ
    rjmp CV_FAIL              ; no terminating EXIT
CV_READ:
    ld r24, X+
    ld r25, X+
    ldi r16, low(LIT_RUNTIME)
    ldi r17, high(LIT_RUNTIME)
    cp r24, r16
    cpc r25, r17
    brne CV_NOT_LITERAL
    rjmp CV_LITERAL
CV_NOT_LITERAL:
    ldi r16, low(XT_DOT_QUOTE)
    ldi r17, high(XT_DOT_QUOTE)
    cp r24, r16
    cpc r25, r17
    brne CV_SUPPORTED_0
    rjmp CV_STRING
CV_SUPPORTED_0:
    ldi r16, low(XT_S_QUOTE)
    ldi r17, high(XT_S_QUOTE)
    cp r24, r16
    cpc r25, r17
    brne CV_SUPPORTED_1
    rjmp CV_STRING
CV_SUPPORTED_1:
    ldi r16, low(XT_BRANCH)
    ldi r17, high(XT_BRANCH)
    cp r24, r16
    cpc r25, r17
    brne CV_SUPPORTED_2
    rjmp CV_BRANCH
CV_SUPPORTED_2:
    ldi r16, low(XT_0BRANCH)
    ldi r17, high(XT_0BRANCH)
    cp r24, r16
    cpc r25, r17
    brne CV_SUPPORTED_3
    rjmp CV_BRANCH
CV_SUPPORTED_3:
    ldi r16, low(XT_QDO_RUNTIME)
    ldi r17, high(XT_QDO_RUNTIME)
    cp r24, r16
    cpc r25, r17
    brne CV_SUPPORTED_4
    rjmp CV_BRANCH
CV_SUPPORTED_4:
    ldi r16, low(XT_LOOP_RUNTIME)
    ldi r17, high(XT_LOOP_RUNTIME)
    cp r24, r16
    cpc r25, r17
    brne CV_SUPPORTED_5
    rjmp CV_BRANCH
CV_SUPPORTED_5:
    ldi r16, low(XT_PLUS_LOOP_RUNTIME)
    ldi r17, high(XT_PLUS_LOOP_RUNTIME)
    cp r24, r16
    cpc r25, r17
    brne CV_SUPPORTED_6
    rjmp CV_BRANCH
CV_SUPPORTED_6:
    ldi r16, low(XT_EXIT)
    ldi r17, high(XT_EXIT)
    cp r24, r16
    cpc r25, r17
    brne CV_NOT_EXIT
    cp XL, r10
    cpc XH, r11
    brne CV_NATIVE             ; early EXIT is allowed
    movw ZL, r12
    push r18
    mov r18, r24
    call CV_OUTPUT_BYTE
    pop r18
    push r18
    mov r18, r25
    call CV_OUTPUT_BYTE
    pop r18
    rjmp CV_SUCCESS
CV_NOT_EXIT:
    cpi r25, high(RAM_DICT_BASE)
    brlo CV_NATIVE
    cpi r25, high(RAM_DICT_END)
    brsh CV_NATIVE
    sbrc r24, 0
    rjmp CV_FAIL
    push XL
    push XH
    call CV_RELOCATE_XT
    pop XH
    pop XL
    brcc CV_NATIVE
    rjmp CV_FAIL
CV_NATIVE:
    movw ZL, r12
    push r18
    mov r18, r24
    call CV_OUTPUT_BYTE
    pop r18
    push r18
    mov r18, r25
    call CV_OUTPUT_BYTE
    pop r18
    movw r12, ZL
    rjmp CV_TOKEN
CV_LITERAL:
    cp XL, r10
    cpc XH, r11
    brlo CV_LITERAL_ROOM
    rjmp CV_FAIL
CV_LITERAL_ROOM:
    movw ZL, r12
    push r18
    mov r18, r24
    call CV_OUTPUT_BYTE
    pop r18
    push r18
    mov r18, r25
    call CV_OUTPUT_BYTE
    pop r18
    ld r18, X+
    ld r19, X+
    push r18
    mov r18, r18
    call CV_OUTPUT_BYTE
    pop r18
    push r18
    mov r18, r19
    call CV_OUTPUT_BYTE
    pop r18
    movw r12, ZL
    rjmp CV_TOKEN
; Convert mirrored RAM branch operand to physical Flash byte address.
CV_BRANCH:
    cp XL, r10
    cpc XH, r11
    brlo CV_BRANCH_ROOM
    rjmp CV_FAIL
CV_BRANCH_ROOM:
    ld r18, X+
    ld r19, X+
    mov r16, r18
    andi r16, 3               ; mirrored aligned RAM address
    breq CV_BRANCH_ALIGNED
    rjmp CV_FAIL
CV_BRANCH_ALIGNED:
    lsr r19
    ror r18
    lds r16, save_convert_body
    lds r17, save_convert_body+1
    cp r18, r16
    cpc r19, r17
    brsh CV_BRANCH_LOW_OK
    rjmp CV_FAIL
CV_BRANCH_LOW_OK:
    cp r18, r10
    cpc r19, r11
    brlo CV_BRANCH_HIGH_OK
    rjmp CV_FAIL
CV_BRANCH_HIGH_OK:
    lds r16, save_convert_delta
    lds r17, save_convert_delta+1
    add r18, r16
    adc r19, r17
    movw ZL, r12
    push r18
    mov r18, r24
    call CV_OUTPUT_BYTE
    pop r18
    push r18
    mov r18, r25
    call CV_OUTPUT_BYTE
    pop r18
    push r18
    mov r18, r18
    call CV_OUTPUT_BYTE
    pop r18
    push r18
    mov r18, r19
    call CV_OUTPUT_BYTE
    pop r18
    movw r12, ZL
    rjmp CV_TOKEN
 ; Both string runtimes use a count cell and even-padded bytes.
CV_STRING:
    cp XL, r10
    cpc XH, r11
    brlo CV_STRING_COUNT
    rjmp CV_FAIL
CV_STRING_COUNT:
    ld r18, X+
    ld r19, X+
    tst r19
    breq CV_STRING_LOW
    rjmp CV_FAIL
CV_STRING_LOW:
    cpi r18, 121
    brlo CV_STRING_LENGTH
    rjmp CV_FAIL
CV_STRING_LENGTH:
    mov r16, r18
    inc r16
    andi r16, 0xFE
    movw r20, XL
    add r20, r16
    adc r21, ZERO
    cp r20, r10
    cpc r21, r11
    brlo CV_STRING_COPY
    rjmp CV_FAIL              ; must leave room for terminating EXIT
CV_STRING_COPY:
    movw ZL, r12
    push r18
    mov r18, r24
    call CV_OUTPUT_BYTE
    pop r18
    push r18
    mov r18, r25
    call CV_OUTPUT_BYTE
    pop r18
    push r18
    mov r18, r18
    call CV_OUTPUT_BYTE
    pop r18
    push r18
    mov r18, r19
    call CV_OUTPUT_BYTE
    pop r18
CV_STRING_BYTE:
    tst r16
    breq CV_STRING_DONE
    ld r18, X+
    push r18
    mov r18, r18
    call CV_OUTPUT_BYTE
    pop r18
    dec r16
    rjmp CV_STRING_BYTE
CV_STRING_DONE:
    movw r12, ZL
    rjmp CV_TOKEN
; Output one converted byte; Z is the physical Flash destination cursor.
; Preserve registers and flags, advance Z exactly as ST Z+ would.
CV_OUTPUT_BYTE:
    push r16
    in r16, CPU_SREG
    push r16
    push r17
    lds r16, save_convert_mode
    cpi r16, 2
    brne CV_OUTPUT_ADVANCE
    push ZL
    push ZH
    lds r16, save_batch_page
    lds r17, save_batch_page+1
    sub ZL, r16
    sbc ZH, r17
    tst ZH
    brne CV_OUTPUT_RESTORE
    cpi ZL, FLASH_PAGE_SIZE
    brsh CV_OUTPUT_RESTORE
    subi ZL, low(-save_page_buffer)
    sbci ZH, high(-save_page_buffer)
    st Z, r18
CV_OUTPUT_RESTORE:
    pop ZH
    pop ZL
CV_OUTPUT_ADVANCE:
    adiw ZL, 1
    pop r17
    pop r16
    out CPU_SREG, r16
    pop r16
    ret

CV_SUCCESS:
    ldi r18, 0xFF
    ldi r19, 0xFF
    ret
CV_FAIL:
    clr r24
    clr r25
    clr r14
    clr r15
    clr r18
    clr r19
    ret
; Map exact RAM code-field XT to native Flash XT. C=1 if not found.
; Preserves r10-r15, Y, IP and Forth return pointer.
CV_RELOCATE_XT:
    movw r8, r24
    lds r20, save_convert_base
    lds r21, save_convert_base+1
    lds XL, ram_latest
    lds XH, ram_latest+1
    lds r22, ram_here
    lds r23, ram_here+1
    sbrs r22, 0
    rjmp CV_RELOC_LOOP
    subi r22, 0xFF
    sbci r23, 0xFF
CV_RELOC_LOOP:
    mov r16, XL
    or r16, XH
    breq CV_RELOC_MISS
    movw ZL, XL
    adiw ZL, 2
    ld r16, Z
    ldi r17, 3
    add r17, r16
    sbrs r16, 0
    inc r17
    movw r24, XL
    add r24, r17
    adc r25, ZERO
    adiw r24, 2
    cp r24, r8
    cpc r25, r9
    breq CV_RELOC_FOUND
    sub r22, XL
    sbc r23, XH
    add r20, r22
    adc r21, r23
    movw r22, XL
    ld r18, X+
    ld r19, X
    movw XL, r18
    rjmp CV_RELOC_LOOP
CV_RELOC_FOUND:
    movw r24, r20
    add r24, r17
    adc r25, ZERO
    lsr r25
    ror r24
    clc
    ret
CV_RELOC_MISS:
    sec
    ret

 ; Stage 5B: validate entire batch, assemble complete pages, write high to low.
; ( -- flag ) Top-level only. Preserve RAM dictionary on failure.
SAVE_WORD:
    ldi r16, high(data_stack)
    cpi YL, low(data_stack)
    cpc YH, r16
    breq SV_EMPTY
    clr r24
    clr r25
    jmp PUSH_CELL_NEXT
SV_EMPTY:
    ldi r16, high(return_stack)
    cp FRP_H, r16
    brne SV_REJECT
    tst FRP_L
    brne SV_REJECT
    lds r16, compile_mode
    tst r16
    brne SV_REJECT
    lds r16, autostart_active
    tst r16
    brne SV_REJECT
    call SAVE_PREFLIGHT
    tst r18
    breq SV_REJECT
    tst r20
    breq SV_REJECT
    ; Reject unowned prefix and odd final extent.
    lds r16, ram_here
    lds r17, ram_here+1
    sbrc r16, 0
    rjmp SV_REJECT
    sub r16, r24
    sbc r17, r25
    cpi r16, low(RAM_DICT_BASE)
    brne SV_REJECT
    cpi r17, high(RAM_DICT_BASE)
    brne SV_REJECT
    sts save_batch_count, r20
    sts save_batch_base, r22
    sts save_batch_base+1, r23
    add r24, r22
    adc r25, r23
    sts save_batch_end, r24
    sts save_batch_end+1, r25
    sts save_batch_index, ZERO
    rjmp SV_VALIDATE
SV_REJECT:
    rjmp SV_FAIL
SV_VALIDATE:
    ldi r16, 1
    sts save_convert_mode, r16
    rcall SV_CONVERT
    tst r18
    breq SV_REJECT
    rcall SV_ADVANCE
    brlo SV_VALIDATE
    ; Entire destination page range must be erased.
    lds ZL, save_batch_base
    lds ZH, save_batch_base+1
    andi ZL, 0x80
    lds r22, save_batch_end
    lds r23, save_batch_end+1
SV_BLANK:
    cp ZL, r22
    cpc ZH, r23
    breq SV_BLANK_DONE
    lpm r16, Z+
    cpi r16, 0xFF
    breq SV_BLANK
    rjmp SV_FAIL
SV_BLANK_DONE:
    sts save_batch_page, r22
    sts save_batch_page+1, r23
SV_PAGE:
    lds r24, save_batch_page
    lds r25, save_batch_page+1
    subi r24, low(FLASH_PAGE_SIZE)
    sbci r25, high(FLASH_PAGE_SIZE)
    sts save_batch_page, r24
    sts save_batch_page+1, r25
    ldi ZL, low(save_page_buffer)
    ldi ZH, high(save_page_buffer)
    ldi r16, FLASH_PAGE_SIZE
    ldi r17, 0xFF
SV_CLEAR_PAGE:
    st Z+, r17
    dec r16
    brne SV_CLEAR_PAGE
    sts save_batch_index, ZERO
SV_MERGE:
    ldi r16, 2
    sts save_convert_mode, r16
    rcall SV_CONVERT
    tst r18
    brne SV_MERGE_OK
    rjmp SV_FAIL
SV_MERGE_OK:
    rcall SV_ADVANCE
    brlo SV_MERGE
    lds ZL, save_batch_page
    lds ZH, save_batch_page+1
    ldi XL, low(save_page_buffer)
    ldi XH, high(save_page_buffer)
    call FLASH_PAGE_WRITE
    brcc SV_WRITTEN
    rjmp SV_FAIL
SV_WRITTEN:
    lds r20, save_batch_base
    lds r21, save_batch_base+1
    movw r22, r20
    andi r22, 0x80
    lds r24, save_batch_page
    lds r25, save_batch_page+1
    cp r24, r22
    cpc r25, r23
    breq SV_COMMIT
    rjmp SV_PAGE
SV_COMMIT:
    sts save_convert_mode, ZERO
    ; Commit live dictionary pointers only after all page verifies pass.
    sts flash_here, r20
    sts flash_here+1, r21
    lsr r21
    ror r20
    sts flash_latest, r20
    sts flash_latest+1, r21
    sts ram_latest, ZERO
    sts ram_latest+1, ZERO
    ldi r16, low(RAM_DICT_BASE)
    ldi r17, high(RAM_DICT_BASE)
    sts ram_here, r16
    sts ram_here+1, r17
    sts ram_thread_here, r16
    sts ram_thread_here+1, r17
    ldi r24, 0xFF
    ldi r25, 0xFF
    jmp PUSH_CELL_NEXT
SV_FAIL:
    sts save_convert_mode, ZERO
    clr r24
    clr r25
    jmp PUSH_CELL_NEXT

; Reuse validated batch base; output mode selects validation or page staging.
SV_CONVERT:
    lds r16, save_batch_index
    lds r22, save_batch_base
    lds r23, save_batch_base+1
    jmp CV_CONVERT_INDEX
SV_ADVANCE:
    lds r16, save_batch_index
    inc r16
    sts save_batch_index, r16
    lds r17, save_batch_count
    cp r16, r17
    ret

; Stage 6: erase only reserved persistent dictionary pages.
; ( -- flag ) Require interpreter context and completely empty RAM dictionary.
ERASE_FLASH_WORD:
    ldi r16, high(data_stack)
    cpi YL, low(data_stack)
    cpc YH, r16
    brne EF_REJECT
    ldi r16, high(return_stack)
    cp FRP_H, r16
    brne EF_REJECT
    tst FRP_L
    brne EF_REJECT
    lds r16, compile_mode
    lds r17, autostart_active
    or r16, r17
    brne EF_REJECT
    lds r16, ram_latest
    lds r17, ram_latest+1
    or r16, r17
    brne EF_REJECT
    lds r16, ram_here
    lds r17, ram_here+1
    cpi r16, low(RAM_DICT_BASE)
    brne EF_REJECT
    cpi r17, high(RAM_DICT_BASE)
    brne EF_REJECT
    lds r16, ram_thread_here
    lds r17, ram_thread_here+1
    cpi r16, low(RAM_DICT_BASE)
    brne EF_REJECT
    cpi r17, high(RAM_DICT_BASE)
    breq EF_BEGIN
EF_REJECT:
    rjmp EF_FAIL
EF_BEGIN:
    ; Hide saved words before any destructive operation. On failure,
    ; leave them hidden; retry erase or recover externally.
    ldi r16, low(FLASH_LAST_HEADER)
    sts flash_latest, r16
    ldi r16, high(FLASH_LAST_HEADER)
    sts flash_latest+1, r16
    ; Block SAVE until erase succeeds (no available pages).
    ldi r16, low(FLASH_DICT_BASE)
    sts flash_here, r16
    ldi r16, high(FLASH_DICT_BASE)
    sts flash_here+1, r16
    ldi XL, low(save_page_buffer)
    ldi XH, high(save_page_buffer)
    ldi r16, FLASH_PAGE_SIZE
    ldi r17, 0xFF
EF_FILL:
    st X+, r17
    dec r16
    brne EF_FILL
    ldi XL, low(save_page_buffer)
    ldi XH, high(save_page_buffer)
    ldi ZL, low(FLASH_DICT_BASE)
    ldi ZH, high(FLASH_DICT_BASE)
EF_PAGE:
    ; Skip already blank pages, avoiding needless erase cycles.
    call FLASH_PAGE_VERIFY
    brcc EF_NEXT
    call FLASH_PAGE_WRITE
    brcs EF_FAIL
EF_NEXT:
    subi ZL, low(-FLASH_PAGE_SIZE)
    sbci ZH, high(-FLASH_PAGE_SIZE)
    cpi ZL, low(FLASH_DICT_END)
    ldi r16, high(FLASH_DICT_END)
    cpc ZH, r16
    brne EF_PAGE
    ; Independent final scan of the entire reserved region.
    ldi ZL, low(FLASH_DICT_BASE)
    ldi ZH, high(FLASH_DICT_BASE)
EF_VERIFY:
    lpm r16, Z+
    cpi r16, 0xFF
    brne EF_FAIL
    cpi ZL, low(FLASH_DICT_END)
    ldi r16, high(FLASH_DICT_END)
    cpc ZH, r16
    brne EF_VERIFY
    ldi r16, low(FLASH_DICT_END)
    sts flash_here, r16
    ldi r16, high(FLASH_DICT_END)
    sts flash_here+1, r16
    ldi r24, 0xFF
    ldi r25, 0xFF
    jmp PUSH_CELL_NEXT
EF_FAIL:
    clr r24
    clr r25
    jmp PUSH_CELL_NEXT

.if PC > (FLASH_DICT_BASE/2)
    .error "Persistence code exceeds BOOT region"
.endif
