.dseg
.org 0x2800
rx_head: .byte 1
rx_tail: .byte 1
rx_overflow: .byte 1
rx_seq_valid: .byte 1       ; 0 until first accepted packet
rx_last_seq: .byte 1        ; last sequence successfully enqueued
rx_pending_seq: .byte 1     ; sequence being processed
rx_pending_type: .byte 1    ; packet type (1=data, 2=session reset)
rx_pending_len: .byte 1
rx_payload_width: .byte 1
rx_packet_buf: .byte 16
rx_ring: .byte 32
tx_output_len: .byte 1
tx_output_buf: .byte RF_OUTPUT_MAX
tx_echo_len: .byte 1
tx_echo_buf: .byte RF_ECHO_MAX
.org 0x28E0
rf_tx_ok: .byte 2       ; successful hardware transmissions
rf_tx_fail: .byte 2     ; MAX_RT events
rf_tx_seq: .byte 1      ; shared output/echo packet sequence
rf_tx_attempts: .byte 1 ; remaining hardware launch attempts
rf_tx_drop: .byte 2     ; packets exhausted after software retries
; Forth memory
.org 0x2900
tib: .byte 256
tib_len: .byte 1
parse_pos: .byte 1
token: .byte 16
token_len: .byte 1
; Forth return pointer lives permanently in r5:r4 (FRP_H:FRP_L).
ram_latest: .byte 2     ; SRAM byte address of newest RAM dictionary header
ram_here: .byte 2       ; alias pointer: next free unified dictionary byte
ram_thread_here: .byte 2 ; next free unified dictionary byte (HERE)
compile_mode: .byte 1    ; 0 interpreting, 1 compiling
compile_loop_depth: .byte 1 ; active compile-time counted loops (max 8)
compile_loop_heads: .byte 16 ; pointers to LEAVE-head cells on data stack
compile_old_thread: .byte 2 ; rollback pointer for compiled bodies
compile_old_here: .byte 2
compile_old_latest: .byte 2
number_lo: .byte 1
number_hi: .byte 1
number_sign: .byte 1
export_base: .byte 2 ; body origin for EXPORT offsets
export_cursor: .byte 2 ; last visited header during bulk EXPORT
; OLED driver: seven bytes, no display framebuffer.
oled_ready: .byte 1
oled_error: .byte 1
oled_address: .byte 1
oled_x: .byte 1
oled_y: .byte 1
oled_char: .byte 1
oled_pass: .byte 1
; Servo hardware PWM state (five bytes).
servo_ready: .byte 1
servo_div: .byte 1
servo_freq: .byte 1
servo_us: .byte 2
; Compiler-only recovery state.
compile_discard: .byte 1
compile_dict_full: .byte 1
compile_old_y: .byte 2
autostart_active: .byte 1 ; startup thread in progress
radio_ready: .byte 1 ; radio initialised and greeting sent
flash_latest: .byte 2 ; Flash WORD address of newest header
flash_here: .byte 2 ; Flash BYTE address of lowest saved header
save_convert_base: .byte 2 ; batch relocation base
save_convert_delta: .byte 2 ; Flash header minus RAM header
save_convert_body: .byte 2 ; first RAM thread token
save_convert_mode: .byte 1 ; 0 idle, 1 validate, 2 page output
save_batch_count: .byte 1
save_batch_index: .byte 1
save_batch_base: .byte 2
save_batch_end: .byte 2
save_batch_page: .byte 2
.org 0x2B00
data_stack: .byte 256
.org 0x2C00
return_stack: .byte 256
.org 0x2D00
save_page_buffer: .byte 128 ; page staging for SAVE
; Unallocated region; headers and bodies share RAM_DICT_BASE..RAM_DICT_END-1.
