/* startup.S
 *
 * AVR32 UC3 reset entry: stack, exception vector base, .data and .bss.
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

#define SYSREG_EVBA 4
#define SYSREG_ECR  0x10
#define SYSREG_BEAR 0x13c
#define SYSREG_RSR_DBG 0x30
#define SYSREG_RAR_DBG 0x50

    .section .reset, "ax", @progbits
    .global _start
    .type   _start, @function
_start:
    lda.w   pc, _start_c

    .text
    .type   _start_c, @function
_start_c:
    /* The loader may jump here with interrupts unmasked (SR.GM=0) */
    ssrf    16
    nop
    nop
    lda.w   sp, _estack

    lda.w   r0, _evba
    mtsr    SYSREG_EVBA, r0

    /* Copy .data from flash */
    lda.w   r0, _data
    lda.w   r1, _edata
    lda.w   r2, _data_lma
    cp.w    r0, r1
    brhs    2f
1:  ld.w    r3, r2++
    st.w    r0++, r3
    cp.w    r0, r1
    brlo    1b
2:
    /* Clear .bss */
    lda.w   r0, _bss
    lda.w   r1, _ebss
    mov     r2, 0
    cp.w    r0, r1
    brhs    4f
3:  st.w    r0++, r2
    cp.w    r0, r1
    brlo    3b
4:
    /* Unmask exceptions, keep interrupts masked */
    csrf    21
    call    main
5:  rjmp    5b

    /* Handlers sit at 4-byte steps from EVBA, from 0x00 (unrecoverable) to
     * 0x100 (supervisor call). Each passes its index to uc3_exception() with
     * the stacked PC and SR, ECR and BEAR; it reports them and spins. EVBA
     * must be 512-byte aligned; the linker script aligns the output section,
     * because a .balign here also pads the input section to 512 bytes. */
    .section .exception, "ax", @progbits
    .global _evba
_evba:
    .set    exc_n, 0
    .rept   65
    mov     r12, exc_n
    .if     exc_n == 7
    rjmp    exc_debug
    .else
    rjmp    exc_common
    .endif
    .set    exc_n, exc_n + 1
    .endr
    /* The breakpoint (0x1C) pushes no frame: PC and SR are in RAR_DBG and
     * RSR_DBG */
exc_debug:
    mfsr    r11, SYSREG_RAR_DBG
    mfsr    r10, SYSREG_RSR_DBG
    rjmp    exc_report
exc_common:
    ld.w    r11, sp[4]
    ld.w    r10, sp[0]
exc_report:
    mfsr    r9, SYSREG_ECR
    mfsr    r8, SYSREG_BEAR
    lda.w   sp, _estack
    lda.w   pc, uc3_exception
