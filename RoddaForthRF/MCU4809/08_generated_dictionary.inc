; Generated from EXPORT-V2 by Rodda Forth Terminal. Do not edit by hand.
; Included before FLASH_LAST_HEADER; branch destinations use label*2.

MakeDef "DOUBLE"
XT_GEN_DOUBLE_663A783ACD:
    jmp DOCOL
    .dw DUP_XT
    .dw XT_PLUS
    .dw XT_EXIT

MakeDef "TPACKET"
XT_GEN_TPACKET_D09E7D50D3:
    jmp DOCOL
    .dw LIT_RUNTIME
    .dw 7
    .dw LIT_RUNTIME
    .dw 8
    .dw XT_PLUS
    .dw XT_EXIT

MakeDef "TBUFFER"
XT_GEN_TBUFFER_E28E1A7B28:
    jmp DOCOL
    .dw LIT_RUNTIME
    .dw 7
    .dw LIT_RUNTIME
    .dw 8
    .dw XT_PLUS
    .dw XT_EXIT

MakeDef "TECHO"
XT_GEN_TECHO_33CC38CA5C:
    jmp DOCOL
    .dw LIT_RUNTIME
    .dw 10
    .dw LIT_RUNTIME
    .dw 0
    .dw XT_DO_RUNTIME
XT_GEN_TECHO_33CC38CA5C_B10:
    .dw XT_I
    .dw XT_DOT
    .dw XT_LOOP_RUNTIME
    .dw XT_GEN_TECHO_33CC38CA5C_B10*2
    .dw XT_EXIT

