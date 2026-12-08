RoddaForthRF v0.9w AUTOSTART
Based on v0.9u. No EEPROM configuration.
K4 held at reset bypasses AUTOSTARTS. Default AUTOSTARTS returns immediately.
RADIO-INIT ( -- ) starts radio and greeting once; returning from AUTOSTARTS starts radio if necessary.
Test default startup and manual AUTOSET, RADIO-INIT, .S, R.S.
Then define : AUTOSTARTS AUTOSET ; and EXPORT AUTOSTARTS, rebuild and flash.
Power-cycle: OLED message then terminal greeting.
Try : AUTOSTARTS RADIO-INIT AUTOSET ; for greeting first.
Try : AUTOSTARTS AUTOSET BEGIN AGAIN ; for standalone. Hold K4 on reset to recover.
Export and rebuild each time. Clear OLED or power-cycle between tests.
No EEPROM images are required; old EEPROM contents are ignored.
Static source checks only; not assembled or hardware tested.
