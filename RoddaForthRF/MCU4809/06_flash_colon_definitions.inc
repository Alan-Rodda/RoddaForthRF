; ------------------------------------------------------------
; v0.7c: permanent high-level Flash colon definitions.
; Thread cells are Flash WORD-address XTs, as required by NEXT_FLASH.
; Each JMP DOCOL is exactly two Flash words, followed by .dw thread.
; ------------------------------------------------------------
; +! ( n addr -- ) : DUP @ ROT + SWAP !
MakeDef "+!"
XT_PLUS_STORE:
    jmp DOCOL
    .dw DUP_XT
    .dw XT_FETCH
    .dw XT_ROT
    .dw XT_PLUS
    .dw XT_SWAP
    .dw XT_STORE
    .dw XT_EXIT

; CELLS ( n -- bytes ) : DUP + (equivalent to 2 *)
MakeDef "CELLS"
XT_CELLS:
    jmp DOCOL
    .dw DUP_XT
    .dw XT_PLUS
    .dw XT_EXIT

; ARRAY@ ( base index -- value ) : CELLS + @
MakeDef "ARRAY@"
XT_ARRAY_FETCH:
    jmp DOCOL
    .dw XT_CELLS
    .dw XT_PLUS
    .dw XT_FETCH
    .dw XT_EXIT

; ARRAY! ( value base index -- ) : CELLS + !
MakeDef "ARRAY!"
XT_ARRAY_STORE:
    jmp DOCOL
    .dw XT_CELLS
    .dw XT_PLUS
    .dw XT_STORE
    .dw XT_EXIT

; ------------------------------------------------------------
; v0.7i: Flash inline operands and executable branch/loop fixtures.
; Flash branch cells contain absolute Flash BYTE destinations (label*2).
; ------------------------------------------------------------
.if ENABLE_FLASH_TESTS
MakeDef "FGLIT"
XT_FG_LIT:
    jmp DOCOL
    .dw LIT_RUNTIME
    .dw 123
    .dw XT_EXIT

; FGBR ( flag -- n ): zero -> 22, nonzero -> 11.
MakeDef "FGBR"
XT_FG_BRANCH:
    jmp DOCOL
    .dw XT_0BRANCH
    .dw FG_BR_ELSE*2
    .dw LIT_RUNTIME
    .dw 11
    .dw XT_BRANCH
    .dw FG_BR_DONE*2
FG_BR_ELSE:
    .dw LIT_RUNTIME
    .dw 22
FG_BR_DONE:
    .dw XT_EXIT

; FGLOOP ( -- sum ): 0 + 1 + 2 = 3.
MakeDef "FGLOOP"
XT_FG_LOOP:
    jmp DOCOL
    .dw LIT_RUNTIME
    .dw 0
    .dw LIT_RUNTIME
    .dw 3
    .dw LIT_RUNTIME
    .dw 0
    .dw XT_DO_RUNTIME
FG_LOOP_BODY:
    .dw XT_I
    .dw XT_PLUS
    .dw XT_LOOP_RUNTIME
    .dw FG_LOOP_BODY*2
    .dw XT_EXIT

; FGPLUS ( -- sum ): 0 + 2 + 4 = 6, increment by 2.
MakeDef "FGPLUS"
XT_FG_PLUS_LOOP:
    jmp DOCOL
    .dw LIT_RUNTIME
    .dw 0
    .dw LIT_RUNTIME
    .dw 6
    .dw LIT_RUNTIME
    .dw 0
    .dw XT_DO_RUNTIME
FG_PLUS_BODY:
    .dw XT_I
    .dw XT_PLUS
    .dw LIT_RUNTIME
    .dw 2
    .dw XT_PLUS_LOOP_RUNTIME
    .dw FG_PLUS_BODY*2
    .dw XT_EXIT

; FGQDO ( -- n ): equal start/limit must skip body, returning 77.
MakeDef "FGQDO"
XT_FG_QDO:
    jmp DOCOL
    .dw LIT_RUNTIME
    .dw 77
    .dw LIT_RUNTIME
    .dw 3
    .dw LIT_RUNTIME
    .dw 3
    .dw XT_QDO_RUNTIME
    .dw FG_QDO_DONE*2
    .dw LIT_RUNTIME
    .dw 999
    .dw XT_LOOP_RUNTIME
    .dw FG_QDO_DONE*2
FG_QDO_DONE:
    .dw XT_EXIT

; FGSTR is still decompilation-only; Flash string runtime not yet supported.
MakeDef "FGSTR"
XT_FG_STRING:
    jmp DOCOL
    .dw XT_DOT_QUOTE
    .dw 5
    .db 72, 101, 108, 108, 111, 0
    .dw XT_EXIT

.endif ; ENABLE_FLASH_TESTS

; CR ( -- ) : send CR/LF to the terminal.
; RADIO-INIT ( -- ): initialise once, including the terminal greeting.
MakeDef "RADIO-INIT"
XT_RADIO_INIT:
    call RADIO_INIT_ONCE
    jmp NEXT

; Default application entry point; exported definitions shadow this header.
MakeDef "AUTOSTARTS"
XT_AUTOSTARTS_DEFAULT:
    jmp DOCOL
    .dw XT_EXIT

.include "08_generated_dictionary.inc"

; AUTOSET: visible hardware test, no stack effect.
MakeDef "AUTOSET"
XT_AUTOSET:
    call OLED_INITIALISE
    brcs AUTOSET_FINISH
    ldi ZL, low(AUTOSET_MESSAGE*2)
    ldi ZH, high(AUTOSET_MESSAGE*2)
    call OLED_MESSAGE
AUTOSET_FINISH:
    jmp NEXT
AUTOSET_MESSAGE:
    .db "AUTOSTART OK",0

FLASH_LAST_HEADER:
MakeDef "CR"
XT_CR:
    jmp OUT_CR
