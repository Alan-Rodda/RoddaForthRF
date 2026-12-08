# RoddaForthRF

## A Runtime Extensible Forth with a Wireless Terminal

RoddaForthRF is a Forth implementation written entirely
in AVR assembly language, supporting wireless interactive
programming using nRF24L01 radio modules.

New Forth definitions can be entered, compiled directly
into SRAM and executed without recompiling or reflashing
the microcontroller firmware.

## Architecture

A key feature of RoddaForthRF is its paired Flash
trampoline mechanism, which allows Flash and SRAM
definitions to interact transparently despite the AVR's
Harvard architecture.

The mechanism avoids memory address-range checks in
the core NEXT routine and maintains a common execution
token format.

## Supported Microcontrollers

- ATmega4809 (Arduino Nano Every):
  Primary implementation and demonstration platform.
- ATmega328P (Arduino Nano):
  Experimental implementation under development.

## Repository Structure

- RoddaForthRF/MCU4809 - ATmega4809 firmware.
- RoddaForthRF/MCU328P - ATmega328P firmware.
- RoddaForthPCTerminal - PC terminal and radio bridge.

## Development Status

This project is a work in progress.

The ATmega4809 implementation is the primary development
and demonstration platform. The ATmega328P implementation
may have incomplete functionality and outstanding issues.

## Development Tools

- Microchip Studio
- AVR Assembler
- .NET / C#
- Arduino IDE
- PowerShell

## Background

This project was inspired by my introduction to Forth
on the Jupiter Ace in 1983.

## Licence

Please refer to LICENSE.txt for the terms and conditions
governing the use of this software.

Copyright Alan Rodda.

## Hackaday Project

Further technical details, project development and a
video demonstration are available on Hackaday:

[RoddaForth - Wireless Forth on AVR](https://hackaday.io/project/207390-roddaforth-wireless-forth-on-avr)
