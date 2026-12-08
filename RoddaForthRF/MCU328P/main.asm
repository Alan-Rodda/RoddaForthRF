; Forth RF v0.8b configurable modular build (default: all features enabled).
; AVRASM2 includes are assembled in the order below; do not reorder.
.include "00_config.inc"
.include "01_sram.inc"
.include "02_trampoline.inc"
.include "03_startup_radio_compiler.inc"
.include "04_threading_dictionary_helpers.inc"
.include "05_flash_primitives.inc"
.include "06_flash_colon_definitions.inc"
