; v0.7h: Flash inline LIT execution; based on hardware-tested v0.7g.
; v0.7g: Flash SEE operand fixtures (decompilation only; do not execute).
; v0.7 WHILE/REPEAT validation candidate. Existing compile support preserved.
; Based on hardware-verified v0.6k. Not yet hardware-tested for WHILE/REPEAT.
; v0.7a LEAVE validation: existing UNLOOP/BRANCH and loop-exit patch chain.
; Experimental protocol v0.5: dynamic payloads, batches up to 16 characters.
; Type=1, length=1..16, sequence, characters; type=2 reset.
; Input type=1 char, type=2 session reset; 4-byte packets. Reverse 1-byte.
; Derived from immutable NanoEvery_RF_Forth_v1.0.asm.
; v8: C, byte comma added to user-provided working v7 baseline.
; v7 adds S" (interpreted and compiled) to v6a.
; Base is the supplied v6a, not the locally edited RCALL-fixed version.
; ASCII-indexed 128-byte Flash key-handler offset dispatch.
; IJMP execution-engine milestone: retains 0xFFFF/0xFFFE RAM markers.
; Derived from verified CREATE marker + BEGIN_COLON branch fix.
; Not hardware-tested. Helpers still use normal CALL/RET.
; NanoEvery_RF_Forth_Register_IP_v4.asm
; AVRASM2 / Microchip Studio - ATmega4809, Arduino Nano Every (20 MHz)
; Startup message transmitted in one PTX session, then return to PRX.
; Echo path retains the known-working buffered RADIO_SEND implementation.
; D7=PA1 CE, D8=PE3 CSN, D11=PE0 MOSI, D12=PE1 MISO, D13=PE2 SCK.
; Channel 76, 250 kbps, fixed 1-byte payload, auto ACK, 16-bit CRC.
; Target selection: 4809 = Nano Every, 328 = original Nano V3.
; v0.8q: 328 target can be selected for an experimental build. Do not flash until assembled and audited.
.equ TARGET_MCU = 328
.if TARGET_MCU == 4809
    .include "m4809def.inc"
.else
    .if TARGET_MCU == 328
        .include "m328pdef.inc"
        ; v0.8q: allow experimental ATmega328P assembly. NOT hardware-verified.
    .else
        .error "Unsupported TARGET_MCU"
    .endif
.endif

; v0.8q: MCU-specific I/O is conditional; first 328 assembly still requires verification.
; v0.8b feature switches (1=enabled, 0=disabled).
; Defaults reproduce v0.8, with no intended change to emitted Flash bytes.
.equ ENABLE_SEE = 1
.equ ENABLE_FLASH_TESTS = 1

; v0.8c: 2048 (original) or 512 bytes of unified RAM dictionary.
; SRAM base and mirrored XT representation remain unchanged on Nano Every.
; Keep the tested Nano Every layout exactly unchanged.
.if TARGET_MCU == 4809
    .equ RAM_DICT_SIZE = 512
    .equ RAM_DICT_BASE = 0x3000
    .equ TIB_CAPACITY = 256
    .equ DATA_STACK_CAPACITY = 256
    .equ RETURN_STACK_CAPACITY = 256
.else
    ; Proposed 328 capacities; full port still blocked above.
    .equ RAM_DICT_SIZE = 512
    .equ RAM_DICT_BASE = 0x0600
    .equ TIB_CAPACITY = 128
    .equ DATA_STACK_CAPACITY = 128
    .equ RETURN_STACK_CAPACITY = 128
.endif
.equ RAM_DICT_END = RAM_DICT_BASE + RAM_DICT_SIZE
 .equ RAM_DICT_LAST_PAGE = high(RAM_DICT_END - 1)

; v0.8h: Flash layout switches. Word addresses in .cseg.
; Nano Every values are intentionally identical to v0.8g.
.if TARGET_MCU == 4809
    .equ FLASH_STARTUP_ORG = 0x0100
    .equ FLASH_PRIMITIVES_ORG = 0x5000
    .equ FLASH_TRAMPOLINE_ORG = 0x3000
    .equ FLASH_TRAMPOLINE_LOW_GATE = 0x2FF0
.else
    ; ATmega328P full 32KB Flash, no bootloader reserved.
    ; 328 Flash mirror maps SRAM 0x0600..0x07FF to word XTs 0x3000..0x31FF.
    .equ FLASH_STARTUP_ORG = 0x0100
    .equ FLASH_PRIMITIVES_ORG = 0x2000
    .equ FLASH_TRAMPOLINE_ORG = 0x3000
    .equ FLASH_TRAMPOLINE_LOW_GATE = 0x2FF0
.endif
.equ FLASH_TRAMPOLINE_HIGH_GATE = FLASH_TRAMPOLINE_ORG + RAM_DICT_SIZE
.equ FLASH_TRAMPOLINE_BYTE_BASE = FLASH_TRAMPOLINE_ORG * 2
; Flash WORD XT = SRAM BYTE address + RAM_XT_OFFSET.
; The mirror is 2 Flash words per 2 SRAM bytes; each entry is 1 RJMP.
.equ RAM_XT_OFFSET = FLASH_TRAMPOLINE_ORG - RAM_DICT_BASE
.equ RAM_IP_BYTE_OFFSET = 2 * RAM_XT_OFFSET
.if TARGET_MCU == 328
    .if RAM_DICT_SIZE != 512
        .error "328 trampoline scaffold currently supports only 512 bytes"
    .endif
.endif


; v0.8l: compile-time sanity checks for the proposed ATmega328P layout.
; The Flash trampoline is a WORD-address region; SRAM addresses are BYTES.
.if TARGET_MCU == 328
    .if RAM_DICT_END > 0x0900
        .error "328 RAM dictionary exceeds SRAM"
    .endif
    .if FLASH_TRAMPOLINE_HIGH_GATE >= 0x4000
        .error "328 trampoline exceeds Flash word address space"
    .endif
    .if FLASH_PRIMITIVES_ORG >= FLASH_TRAMPOLINE_LOW_GATE
        .error "328 primitive start overlaps trampoline region"
    .endif
    .if (RAM_DICT_BASE & 1) != 0
        .error "328 RAM dictionary base must be even"
    .endif
.endif



.def temp   = r16
.def count  = r17
.def flags  = r18
.def regnum = r20
.def value  = r21
.def ticks  = r22
.def char   = r23
.def FRP_L  = r4
.def FRP_H  = r5

 ; MakeDef "NAME" - linked Flash header, no explicit word labels.
; Link and PC are Flash WORD addresses in AVRASM2 .cseg.
.set Link = 0
.macro MakeDef
    .set CurrentDef = PC
    .dw Link
    .if (STRLEN(@0) & 1) == 0
        .db STRLEN(@0), @0, 0
    .else
        .db STRLEN(@0), @0
    .endif
    .set Link = CurrentDef
.endmacro

; Standalone name metadata for internal runtime routines.
; Layout in Flash byte order: optional pad, magic (2), name, length, code.
; The final length byte is immediately before the routine's word-aligned XT.
; This does NOT add a dictionary link or any runtime jump.
.macro RuntimeName
    .if (STRLEN(@0) & 1) == 0
        ; One .db directive: AVRASM2 pads each .db in .cseg to a full word.
        ; Splitting the pad into a separate .db would leave a zero byte
        ; immediately before the XT instead of the name length.
        .db 0, 0xA5, 0x5A, @0, STRLEN(@0)
    .else
        .db 0xA5, 0x5A, @0, STRLEN(@0)
    .endif
.endmacro

.equ CE_MASK   = 0x02
.equ CSN_MASK  = 0x08
.equ SPI_OUT   = 0x0D
.equ MISO_MASK = 0x02
