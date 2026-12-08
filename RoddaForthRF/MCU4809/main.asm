; Forth RF ATmega4809 v0.10a: TICKS.
; AVRASM2 includes are assembled in the order below; do not reorder.
.include "00_config.inc"
.include "01_sram.inc"
.include "02_trampoline.inc"
.include "03_startup_radio_compiler.inc"
.include "04_threading_dictionary_helpers.inc"
.include "05_flash_primitives.inc"
.include "07_export.inc"
.include "09_oled_ssd1306.inc"
.include "10_buttons.inc"
.include "11_servo.inc"
.include "06_flash_colon_definitions.inc"
