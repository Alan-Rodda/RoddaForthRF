RoddaForth RF ATmega4809 v0.8r PAIRED

Built from v0.8p; v0.8q executable FlashToken format is NOT used.
Replace the firmware source .asm/.inc files together and rebuild in Microchip Studio.
Expected banner: Forth RF ATmega4809 v0.8r PAIRED
The supplied 08_generated_dictionary.inc contains the baseline DOUBLE definition.
All assembly files terminate with a newline.

If you installed v0.8q's Terminal/ExportSupport.cs, replace it with the version
in this package. It restores the existing two-byte .dw XT conversion format.
Program.cs and terminal project/config files do not need changing.
Do not retain a v0.8q generated dictionary containing FlashToken directives.

Design:
- NEXT always LPM-fetches a two-byte token and dispatches it using IJMP.
- Each even trampoline WORD slot contains its original RJMP entry.
- Its previously unused odd WORD slot contains .dw RAM_NEXT_HANDLER.
- For SRAM cell A, a RAM continuation IP is the Flash BYTE address 2*A+2.
- NEXT fetches the odd slot and advances IP to 2*A+4. The handler recovers
  A=(IP>>1)-2, reads the RAM XT, and sets the next continuation to 2*(A+2)+2.
- DOCOL/EXIT save/restore the same two-byte IP; no primitive call wrappers,
  third return-stack byte or persistent RAM/Flash call-context flag.
- A one-byte transient inline_offset selects LD versus LPM for operands.
  RAM token dispatch sets it; inline readers consume it; NEXT clears it.
- Branch operands keep their pre-v0.8q format. RAM branch consumption adds
  the odd-slot adjustment; compiler, SEE and EXPORT representations stay intact.
- No instruction-pointer address-range checks in NEXT or inline readers.
  Dictionary allocation, memory access validation and SEE retain their checks.
- Flash and RAM tokens remain two bytes. Trampoline gaps are now populated;
  its reserved address span does not grow.
- OLED/buttons unchanged. Servo retains 900..2100 microsecond range.

Validation:
Python instruction simulation passed the interpreter/compiler, mixed nested
Flash/RAM calls, literals, branches, loops, strings, SEE, EXPORT and peripherals.
No real AVRASM2 build or hardware validation was available here.
After flashing, paste Tests/TRAMPOLINE-TEST.fth using F2 and compare EXPECTED.txt.
Then re-enter and run your PANEL application to exercise peripherals together.
