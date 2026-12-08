.dseg
.if TARGET_MCU == 4809
    .org 0x2800
.else
    .org 0x0100
.endif
rx_head: .byte 1
rx_tail: .byte 1
tx_head: .byte 1
tx_tail: .byte 1
rx_overflow: .byte 1
tx_overflow: .byte 1
rx_seq_valid: .byte 1       ; 0 until first accepted packet
rx_last_seq: .byte 1        ; last sequence successfully enqueued
rx_pending_seq: .byte 1     ; sequence being processed
rx_pending_type: .byte 1    ; packet type (1=data, 2=session reset)
rx_pending_len: .byte 1
rx_payload_width: .byte 1
rx_packet_buf: .byte 16
rx_ring: .byte 32
tx_ring: .byte 32
; Forth memory
.if TARGET_MCU == 4809
    .org 0x2900
.else
    .org 0x0180
.endif
tib: .byte TIB_CAPACITY
tib_len: .byte 1
parse_pos: .byte 1
token: .byte 16
token_len: .byte 1
stack_depth: .byte 1
; Forth return pointer lives permanently in r5:r4 (FRP_H:FRP_L).
forth_ip: .byte 2        ; Legacy SRAM IP slot; runtime IP is r3:r2
ram_latest: .byte 2     ; SRAM byte address of newest RAM dictionary header
ram_here: .byte 2       ; alias pointer: next free unified dictionary byte
ram_thread_here: .byte 2 ; next free unified dictionary byte (HERE)
compile_mode: .byte 1    ; 0 interpreting, 1 compiling
compile_loop_depth: .byte 1 ; active compile-time counted loops (max 8)
compile_loop_heads: .byte 16 ; pointers to LEAVE-head cells on data stack
ram_next_slot: .byte 1  ; unused legacy variable
compile_old_thread: .byte 2 ; rollback pointer for compiled bodies
compile_old_here: .byte 2
compile_old_latest: .byte 2
number_lo: .byte 1
number_hi: .byte 1
number_sign: .byte 1
print_started: .byte 1
.if TARGET_MCU == 4809
    .org 0x2B00
.else
    .org 0x0300
.endif
data_stack: .byte DATA_STACK_CAPACITY
.if TARGET_MCU == 4809
    .org 0x2C00
.else
    .org 0x0380
.endif
return_stack: .byte RETURN_STACK_CAPACITY
.if TARGET_MCU == 4809
    .org 0x2D00
.else
    .org 0x0400
.endif
; Legacy header region no longer used: headers and bodies share 0x3000..0x37FF.

; v0.8l: ensure proposed 328 static SRAM regions do not overlap.
; These are layout checks only; no ATmega328P runtime support is implied.
.if TARGET_MCU == 328
    .if (tx_ring + 32) > 0x0180
        .error "328 radio state overlaps TIB region"
    .endif
    .if (print_started + 1) > 0x0300
        .error "328 TIB/parser state overlaps data stack"
    .endif
    .if (data_stack + DATA_STACK_CAPACITY) > 0x0380
        .error "328 data stack overlaps Forth return stack"
    .endif
    .if (return_stack + RETURN_STACK_CAPACITY) > 0x0400
        .error "328 Forth return stack overlaps reserved region"
    .endif
    .if RAM_DICT_BASE < 0x0400
        .error "328 RAM dictionary overlaps reserved lower SRAM"
    .endif
.endif
