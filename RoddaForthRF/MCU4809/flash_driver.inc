; ATmega4809 Flash page driver. Assemble in BOOT.
; Z = physical Flash BYTE address, X = 128-byte SRAM source.
; FLASH_PAGE_WRITE and FLASH_PAGE_VERIFY preserve X, Z and r20-r29
; (except X/Z as explicitly restored), r0-r15; clobber r16-r19/SREG.
; Carry clear = success, set = failure. Caller owns source validity.
; No concurrent NVM operations allowed. Write masks interrupts.

FLASH_CHECK_PAGE:
    mov r16, ZL
    andi r16, FLASH_PAGE_SIZE-1
    brne FLASH_CHECK_BAD
    ldi r16, low(FLASH_DICT_BASE)
    ldi r17, high(FLASH_DICT_BASE)
    cp ZL, r16
    cpc ZH, r17
    brlo FLASH_CHECK_BAD
    ldi r16, low(FLASH_DICT_END)
    ldi r17, high(FLASH_DICT_END)
    cp ZL, r16
    cpc ZH, r17
    brsh FLASH_CHECK_BAD
    clc
    ret
FLASH_CHECK_BAD:
    sec
    ret

; Fail closed on WRERROR; do not silently clear an existing error.
FLASH_WAIT:
    lds r16, NVMCTRL_STATUS
    mov r17, r16
    andi r17, 0x03
    brne FLASH_WAIT
    sbrc r16, 2
    rjmp FLASH_CHECK_BAD
    clc
    ret

FLASH_BUFFER_CLEAR:
    rcall FLASH_WAIT
    brcs FLASH_BUFFER_RETURN
    ldi r16, 0x04
    ldi r17, 0x9D
    out CPU_CCP, r17
    sts NVMCTRL_CTRLA, r16
    rcall FLASH_WAIT
FLASH_BUFFER_RETURN:
    ret

FLASH_PAGE_WRITE:
    rcall FLASH_CHECK_PAGE
    brcs FLASH_WRITE_REJECT
    in r18, CPU_SREG
    cli
    push r18
    push XL
    push XH
    push ZL
    push ZH
    rcall FLASH_BUFFER_CLEAR
    brcs FLASH_WRITE_FAIL
    ; Map physical Flash address into data space.
    subi ZL, low(-FLASH_MAP_BASE)
    sbci ZH, high(-FLASH_MAP_BASE)
    ldi r19, FLASH_PAGE_SIZE
FLASH_WRITE_LOAD:
    ld r18, X+
    st Z+, r18
    dec r19
    brne FLASH_WRITE_LOAD
    ; Last buffer store selects the destination page.
    ldi r16, 0x03
    ldi r17, 0x9D
    out CPU_CCP, r17
    sts NVMCTRL_CTRLA, r16
    rcall FLASH_WAIT
    brcs FLASH_WRITE_FAIL
    pop ZH
    pop ZL
    pop XH
    pop XL
    rcall FLASH_PAGE_VERIFY
    brcs FLASH_WRITE_RESTORE_FAIL
    pop r18
    out CPU_SREG, r18
    clc
    ret
FLASH_WRITE_FAIL:
    pop ZH
    pop ZL
    pop XH
    pop XL
FLASH_WRITE_RESTORE_FAIL:
    pop r18
    out CPU_SREG, r18
FLASH_WRITE_REJECT:
    sec
    ret

FLASH_PAGE_VERIFY:
    rcall FLASH_CHECK_PAGE
    brcs FLASH_VERIFY_REJECT
    rcall FLASH_WAIT
    brcs FLASH_VERIFY_REJECT
    push XL
    push XH
    push ZL
    push ZH
    ldi r19, FLASH_PAGE_SIZE
FLASH_VERIFY_LOOP:
    ld r16, X+
    lpm r17, Z+
    cp r16, r17
    brne FLASH_VERIFY_BAD
    dec r19
    brne FLASH_VERIFY_LOOP
    clc
    rjmp FLASH_VERIFY_RESTORE
FLASH_VERIFY_BAD:
    sec
FLASH_VERIFY_RESTORE:
    pop ZH
    pop ZL
    pop XH
    pop XL
    ret
FLASH_VERIFY_REJECT:
    sec
    ret

.if PC > (FLASH_DICT_BASE/2)
    .error "Flash driver exceeds BOOT region"
.endif
