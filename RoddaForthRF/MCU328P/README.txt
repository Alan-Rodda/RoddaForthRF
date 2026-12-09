RoddaForthRF ATmega328P v0.1a CORE — initial build candidate
Based on v0.9w full source plus v0.9x/y/z and v0.10a patches.
Create a new AVR Assembler project for ATmega328P in Microchip Studio.
Copy these files into the project directory; assemble main.asm only.
Use a standard 16 MHz Nano; nRF24 CE D7, CSN D8, MOSI D11, MISO D12, SCK D13.
D10 (hardware SS) is configured as output high. IRQ not required.
Use existing typed-packet bridge v0.7 and PC terminal unchanged.
SRAM: 0100 radio, 0200 TIB and state, 0400 data stack (256), 0500 return stack (256), 0600 dictionary (512), 0800 hardware stack reserve (256).
Flash word addresses 0600..07FF are paired trampoline slots. RESET at 0800.
NEXT and paired dispatch unchanged. No RTC/TICKS@, GPIO, OLED, servo, keys or autostart in this initial port. MS is approximate software delay plus radio polling. Generated dictionary reset to DOUBLE.
Not assembled or hardware tested here. First build in Microchip Studio and report diagnostics. Do not flash until build succeeds and memory layout is verified.
