/* linker.ld
 *
 * AT32UC3L064: 64 KB flash at 0x80000000, the first 8 KB held by the
 * factory UART bootloader; 16 KB SRAM at 0x0.
 *
 * Copyright (C) 2006-2026 wolfSSL Inc.
 *
 * This file is part of wolfSSL.
 *
 * wolfSSL is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * wolfSSL is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1335, USA
 */

OUTPUT_ARCH(avr32:uc)
ENTRY(_start)

STACK_SIZE = DEFINED(STACK_SIZE) ? STACK_SIZE : 0x1800;

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x80002000, LENGTH = 56K
    RAM (rwx)   : ORIGIN = 0x00000008, LENGTH = 16K - 8
}

SECTIONS
{
    .text :
    {
        KEEP(*(.reset))
        *(.text*)
        *(.rodata*)
        . = ALIGN(4);
    } > FLASH

    /* EVBA must be 512-byte aligned; a separate output section keeps that
     * alignment off .text, which has to start at ORIGIN. */
    .exception : ALIGN(0x200)
    {
        KEEP(*(.exception))
        . = ALIGN(4);
    } > FLASH

    _data_lma = .;

    .data : AT(_data_lma)
    {
        _data = .;
        *(.data*)
        . = ALIGN(4);
        _edata = .;
    } > RAM

    .bss (NOLOAD) :
    {
        _bss = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > RAM

    /* Not cleared at start-up: survives a watchdog reset */
    .noinit (NOLOAD) :
    {
        *(.noinit*)
        . = ALIGN(4);
    } > RAM

    _end = .;
    _heap_start = .;
    _estack = ORIGIN(RAM) + LENGTH(RAM);
    _heap_end = _estack - STACK_SIZE;

    ASSERT(_heap_start <= _heap_end, "no room for the stack")
    ASSERT((_heap_end & 3) == 0, "STACK_SIZE must be a multiple of 4")
    ASSERT(LOADADDR(.data) + SIZEOF(.data) <= ORIGIN(FLASH) + LENGTH(FLASH),
           "image does not fit in flash")
}
