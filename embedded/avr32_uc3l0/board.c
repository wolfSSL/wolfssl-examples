/* board.c
 *
 * UC3-L0 Xplained board support: 40 MHz clock from the DFLL locked to the
 * 32.768 kHz crystal (RC120M if the crystal does not start), USART2 console
 * (the board controller's USB CDC port, 57600 8N1), cycle counter time base,
 * a small printf and newlib system calls.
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

#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#include <errno.h>
#include <sys/stat.h>

#include "board.h"

int uc3_printf(const char *fmt, ...);

#define CONSOLE_BAUD        57600UL

/* FLASHCDW, PM and SCIF (doc32099 sections 8, 12 and 13). Locked PM/SCIF
 * registers take an UNLOCK write of 0xAA plus the register offset first. */
#define FLASHCDW_FCR        (*(volatile uint32_t *)0xFFFE0000UL)
#define FLASHCDW_FCMD       (*(volatile uint32_t *)0xFFFE0004UL)
#define FLASHCDW_FSR        (*(volatile uint32_t *)0xFFFE0008UL)
#define FCR_FWS             (1UL << 6)
#define FCR_SEQBUF          (1UL << 9)
#define FCR_BRBUF           (1UL << 10)
#define FCMD_KEY            (0xA5UL << 24)
#define FCMD_CMD_HSEN       0x10UL
#define FSR_FRDY            (1UL << 0)
#define FSR_HSMODE          (1UL << 6)

#define PM_REG(o)           (*(volatile uint32_t *)(0xFFFF1400UL + (o)))
#define PM_MCCTRL_OFF       0x00
#define PM_CPUSEL_OFF       0x04
#define PM_PBASEL_OFF       0x0C
#define PM_PBBSEL_OFF       0x10
#define PM_UNLOCK           PM_REG(0x58)
#define PM_SR               PM_REG(0xD4)
#define PM_SR_CKRDY         (1UL << 5)
#define PM_MCSEL_RCSYS      0UL
#define PM_MCSEL_DFLL0      2UL
#define PM_MCSEL_RC120M     3UL
/* fsel = fmain / 2^(SEL+1) */
#define PM_SEL_DIV2         ((1UL << 7) | 0UL)
#define PM_SEL_DIV4         ((1UL << 7) | 1UL)
#define PM_SEL_DIV8         ((1UL << 7) | 2UL)
#define PM_SEL_HZ(f, div)   ((f) >> (((div) & 7UL) + 1UL))
#define RC120M_HZ           120000000UL
#define DFLL0_HZ            80000000UL

#define SCIF_REG(o)         (*(volatile uint32_t *)(0xFFFF1800UL + (o)))
#define SCIF_UNLOCK         SCIF_REG(0x18)
#define SCIF_RC120MCR_OFF   0x58
#define SCIF_RC120MCR_EN    (1UL << 0)
#define SCIF_PCLKSR         SCIF_REG(0x14)
#define SCIF_PCLKSR_OSC32RDY (1UL << 0)
#define SCIF_PCLKSR_DFLL0LOCKF (1UL << 9)
#define SCIF_PCLKSR_DFLL0RDY (1UL << 14)
#define SCIF_OSCCTRL32_OFF  0x20
#define SCIF_DFLL0CONF_OFF  0x24
#define SCIF_DFLL0FMUL_OFF  0x28
#define SCIF_DFLL0STEP_OFF  0x2C
#define SCIF_DFLL0SSG_OFF   0x30
#define SCIF_GCCTRL0        SCIF_REG(0x70)
/* 2-pin crystal on XIN32/XOUT32 (pinsel 0), 32 kHz output on, 131072 RCSYS
 * cycles startup */
#define SCIF_OSCCTRL32_VAL  ((5UL << 16) | (1UL << 8) | (1UL << 2) | 1UL)
#define SCIF_DFLL0CONF_EN   (1UL << 0)
#define SCIF_DFLL0CONF_MODE (1UL << 1)
/* Generic clock 0 is the DFLL reference; source 1 is CLK_32 (OSC32K) */
#define SCIF_GCCTRL_OSC32K  ((1UL << 8) | 1UL)
/* 16.16 multiplier: 80 MHz / 32768 Hz = 2441.40625 */
#define DFLL0_FMUL_80MHZ    0x09896800UL
#define DFLL0_STEP_INIT     ((4UL << 16) | 4UL)
/* (80 - 40) * 255 / (150 - 40) */
#define DFLL0_COARSE_80MHZ  (92UL << 24)
#define DFLL_TRIES          4
#define PM_PBAMASK_OFF      0x28
#define PM_PBAMASK_FREQM    (1UL << 7)

#define FREQM_REG(o)        (*(volatile uint32_t *)(0xFFFF2800UL + (o)))
#define FREQM_CTRL          FREQM_REG(0x00)
#define FREQM_MODE          FREQM_REG(0x04)
#define FREQM_STATUS        FREQM_REG(0x08)
#define FREQM_VALUE         FREQM_REG(0x0C)
#define FREQM_CTRL_START    (1UL << 0)
#define FREQM_STATUS_BUSY   (1UL << 0)
#define FREQM_STATUS_RCLKBUSY (1UL << 1)
#define FREQM_CLK_DFLL0     7UL
#define FREQM_CLK_RC120M    15UL
/* REFCEN, REFNUM 128, REFSEL OSC32 (1). The count over 128 periods of
 * 32.768 kHz is the clock in Hz / 256. */
#define FREQM_MODE_VAL(clk) ((1UL << 31) | ((clk) << 16) | (128UL << 8) | 1UL)
#define FREQM_HZ(val)       ((val) << 8)
#define DFLL0_HZ_MIN        (DFLL0_HZ - DFLL0_HZ / 100UL)
#define DFLL0_HZ_MAX        (DFLL0_HZ + DFLL0_HZ / 100UL)
/* Poll bound for the crystal startup and the DFLL lock, in loop iterations
 * at the 30 MHz RC120M clock; well above the 131072 RCSYS cycle startup
 * count */
#define CLK_POLL_MAX        12000000UL
/* Poll bound for a flash command run from the 115 kHz RCSYS clock */
#define FLASH_POLL_MAX      100000UL

#define UNLOCK_KEY          (0xAAUL << 24)

/* USART2 on PA06 (TX) / PA07 (RX), peripheral function B */
#define USART_REG(o)        (*(volatile uint32_t *)(0xFFFF3800UL + (o)))
#define USART_CR            USART_REG(0x00)
#define USART_MR            USART_REG(0x04)
#define USART_IDR           USART_REG(0x0C)
#define USART_CSR           USART_REG(0x14)
#define USART_THR           USART_REG(0x1C)
#define USART_BRGR          USART_REG(0x20)
#define CR_RSTRX            (1UL << 2)
#define CR_RSTTX            (1UL << 3)
#define CR_RXEN             (1UL << 4)
#define CR_TXEN             (1UL << 6)
#define CR_RSTSTA           (1UL << 8)
#define MR_CHRL_8           (3UL << 6)
#define MR_PAR_NONE         (4UL << 9)
#define CSR_TXRDY           (1UL << 1)

#define GPIOA_REG(o)        (*(volatile uint32_t *)(0xFFFF2C00UL + (o)))
#define GPIO_GPERC          GPIOA_REG(0x08)
#define GPIO_PMR0S          GPIOA_REG(0x14)
#define GPIO_PMR1C          GPIOA_REG(0x28)
#define GPIO_PMR2C          GPIOA_REG(0x38)
#define CONSOLE_PINS        ((1UL << 6) | (1UL << 7))

/* COUNT system register: increments once per CPU clock */
#define SYSREG_COUNT        264
#define SYSREG_COMPARE      268

static void pm_write(uint32_t off, uint32_t val)
{
    while ((PM_SR & PM_SR_CKRDY) == 0)
        ;
    PM_UNLOCK = UNLOCK_KEY | off;
    PM_REG(off) = val;
}

static int clock_on_dfll;
static uint32_t cpu_hz;
static int console_up;

/* The last exception, for a debugger when it hit before the console was
 * up: index, ECR, PC, SR, BEAR */
volatile uint32_t uc3_fault[5];

static void scif_write(uint32_t off, uint32_t val)
{
    SCIF_UNLOCK = UNLOCK_KEY | off;
    SCIF_REG(off) = val;
}

/* Wait until (*reg & mask) == want */
static int reg_wait(volatile uint32_t *reg, uint32_t mask, uint32_t want)
{
    uint32_t n;

    for (n = 0; n < CLK_POLL_MAX; n++) {
        if ((*reg & mask) == want)
            return 0;
    }
    return -1;
}

#define scif_wait(mask) reg_wait(&SCIF_PCLKSR, (mask), (mask))

/* DFLL0 closed loop at 80 MHz. DFLL0RDY stays low until DFLL0CONF.EN is
 * set; after that every DFLL register write waits for it. The loop starts
 * from the COARSE value for 80 MHz in the 40-150 MHz range, not from the
 * 40 MHz floor. */
static const uint32_t dfll_cfg[][2] = {
    { SCIF_DFLL0STEP_OFF, DFLL0_STEP_INIT },
    { SCIF_DFLL0FMUL_OFF, DFLL0_FMUL_80MHZ },
    { SCIF_DFLL0SSG_OFF, 0 },
    { SCIF_DFLL0CONF_OFF, SCIF_DFLL0CONF_EN | SCIF_DFLL0CONF_MODE |
        DFLL0_COARSE_80MHZ },
};

/* FREQM counts a clock against the 32.768 kHz crystal, independent of the
 * DFLL lock flags */
static int clk_measure(uint32_t clk, uint32_t *val)
{
    if ((PM_REG(PM_PBAMASK_OFF) & PM_PBAMASK_FREQM) == 0)
        pm_write(PM_PBAMASK_OFF, PM_REG(PM_PBAMASK_OFF) | PM_PBAMASK_FREQM);
    FREQM_MODE = FREQM_MODE_VAL(clk);
    if (reg_wait(&FREQM_STATUS, FREQM_STATUS_RCLKBUSY, 0) != 0)
        return -1;
    FREQM_CTRL = FREQM_CTRL_START;
    if (reg_wait(&FREQM_STATUS, FREQM_STATUS_BUSY, 0) != 0)
        return -1;
    *val = FREQM_VALUE & 0x00FFFFFFUL;
    return 0;
}

static void dfll_stop(void)
{
    /* Slow it to the floor before disabling it */
    scif_write(SCIF_DFLL0CONF_OFF, SCIF_DFLL0CONF_EN);
    (void)scif_wait(SCIF_PCLKSR_DFLL0RDY);
    scif_write(SCIF_DFLL0CONF_OFF, 0);
}

static int dfll_start(void)
{
    unsigned int i;
    unsigned int t;
    uint32_t val;
    int ret = -1;

    if ((SCIF_PCLKSR & SCIF_PCLKSR_OSC32RDY) == 0) {
        /* Configure first: changing OSC32EN together with MODE or
         * STARTUP is not allowed */
        scif_write(SCIF_OSCCTRL32_OFF, SCIF_OSCCTRL32_VAL & ~1UL);
        scif_write(SCIF_OSCCTRL32_OFF, SCIF_OSCCTRL32_VAL);
        if (scif_wait(SCIF_PCLKSR_OSC32RDY) != 0)
            return -1;
    }
    SCIF_GCCTRL0 = SCIF_GCCTRL_OSC32K;
    /* The fine lock flag alone is not trusted: the frequency is measured
     * after every lock, and a wrong one restarts the DFLL */
    for (t = 0; t < DFLL_TRIES && ret != 0; t++) {
        dfll_stop();
        scif_write(SCIF_DFLL0CONF_OFF, SCIF_DFLL0CONF_EN);
        for (i = 0; i < sizeof(dfll_cfg) / sizeof(dfll_cfg[0]); i++) {
            if (scif_wait(SCIF_PCLKSR_DFLL0RDY) != 0)
                break;
            scif_write(dfll_cfg[i][0], dfll_cfg[i][1]);
        }
        if (i == sizeof(dfll_cfg) / sizeof(dfll_cfg[0]) &&
                scif_wait(SCIF_PCLKSR_DFLL0LOCKF) == 0 &&
                clk_measure(FREQM_CLK_DFLL0, &val) == 0 &&
                FREQM_HZ(val) >= DFLL0_HZ_MIN &&
                FREQM_HZ(val) <= DFLL0_HZ_MAX)
            ret = 0;
    }
    if (ret != 0)
        dfll_stop();
    return ret;
}

/* PBB carries the FLASHCDW interface, which must run at the CPU clock */
static void clock_div(uint32_t div)
{
    pm_write(PM_CPUSEL_OFF, div);
    pm_write(PM_PBASEL_OFF, div);
    pm_write(PM_PBBSEL_OFF, div);
    while ((PM_SR & PM_SR_CKRDY) == 0)
        ;
}

/* 40 MHz from the DFLL at 80 MHz / 2. One wait state needs high speed read
 * mode above 30 MHz (50 MHz limit); 40 MHz is the 20% margin that Rev. B
 * DFLL erratum 11 asks for. The read mode is switched while running from
 * RCSYS (115 kHz), which covers the 500 ns settling time of the Rev. B
 * erratum whatever clock the loader left. */
static void clock_init(void)
{
    uint32_t n;
    uint32_t div;
    int hs;

    pm_write(PM_MCCTRL_OFF, PM_MCSEL_RCSYS);
    while ((PM_SR & PM_SR_CKRDY) == 0)
        ;

    FLASHCDW_FCR |= FCR_FWS | FCR_SEQBUF | FCR_BRBUF;
    while ((FLASHCDW_FSR & FSR_FRDY) == 0)
        ;
    FLASHCDW_FCMD = FCMD_KEY | FCMD_CMD_HSEN;
    /* Still on RCSYS here, so the bound is in RCSYS polls */
    n = FLASH_POLL_MAX;
    while ((FLASHCDW_FSR & FSR_FRDY) == 0 && --n != 0)
        ;
    hs = (FLASHCDW_FSR & (FSR_FRDY | FSR_HSMODE)) == (FSR_FRDY | FSR_HSMODE);
    /* RC120M can run up to about 150 MHz, so /4 needs high speed read
     * mode; without it RC120M runs at /8 and the DFLL at /4 (20 MHz),
     * within the 30 MHz normal read mode limit */
    div = hs ? PM_SEL_DIV4 : PM_SEL_DIV8;

    SCIF_UNLOCK = UNLOCK_KEY | SCIF_RC120MCR_OFF;
    SCIF_REG(SCIF_RC120MCR_OFF) = SCIF_RC120MCR_EN;
    while ((SCIF_REG(SCIF_RC120MCR_OFF) & SCIF_RC120MCR_EN) == 0)
        ;

    /* RC120M must be divided by at least 4 before it becomes the main
     * clock */
    clock_div(div);
    pm_write(PM_MCCTRL_OFF, PM_MCSEL_RC120M);
    while ((PM_SR & PM_SR_CKRDY) == 0)
        ;
    cpu_hz = PM_SEL_HZ(RC120M_HZ, div);

    /* RC120M is too far off for a UART or for timing (measured about 8%
     * fast on one board). Switch to the DFLL at the same divider when it
     * locks, then speed up; otherwise stay on RC120M at its measured
     * rate. */
    if (dfll_start() == 0) {
        pm_write(PM_MCCTRL_OFF, PM_MCSEL_DFLL0);
        while ((PM_SR & PM_SR_CKRDY) == 0)
            ;
        div = hs ? PM_SEL_DIV2 : PM_SEL_DIV4;
        clock_div(div);
        cpu_hz = PM_SEL_HZ(DFLL0_HZ, div);
        clock_on_dfll = 1;
    }
    else if (clk_measure(FREQM_CLK_RC120M, &n) == 0) {
        cpu_hz = PM_SEL_HZ(FREQM_HZ(n), div);
    }
}

static void uart_init(void)
{
    /* 16x oversampling, divider in eighths: CD + FP/8 = PBA / (16 * baud) */
    uint32_t cd8 = (cpu_hz + CONSOLE_BAUD) / (2UL * CONSOLE_BAUD);

    GPIO_PMR0S = CONSOLE_PINS;
    GPIO_PMR1C = CONSOLE_PINS;
    GPIO_PMR2C = CONSOLE_PINS;
    GPIO_GPERC = CONSOLE_PINS;

    USART_IDR = 0xFFFFFFFFUL;
    USART_CR = CR_RSTRX | CR_RSTTX | CR_RSTSTA;
    USART_MR = MR_CHRL_8 | MR_PAR_NONE;
    USART_BRGR = (cd8 >> 3) | ((cd8 & 7UL) << 16);
    USART_CR = CR_RXEN | CR_TXEN;
    console_up = 1;
}

static void uart_putc(char c)
{
    while ((USART_CSR & CSR_TXRDY) == 0)
        ;
    USART_THR = (uint32_t)(uint8_t)c;
}

/* Stack high-water mark: the stack (from _heap_end up to _estack) is painted
 * at start-up and the untouched words are counted later. The stack grows
 * down into the heap, so "used" reaching STACK_SIZE means it overflowed. */
#define STACK_FILL          0xA5A5A5A5UL
#define PM_RCAUSE           PM_REG(0x180)
#define PM_RCAUSE_WDT       (1UL << 3)
#define WDT_CTRL            (*(volatile uint32_t *)0xFFFF2000UL)
#define WDT_CTRL_EN         (1UL << 0)
#define WDT_CTRL_DAR        (1UL << 1)
#define WDT_CTRL_FCD        (1UL << 7)
#define WDT_CTRL_CEN        (1UL << 16)
#define WDT_CTRL_KEY1       (0x55UL << 24)
#define WDT_CTRL_KEY2       (0xAAUL << 24)
#define WDT_CTRL_KEY_MASK   (0xFFUL << 24)

extern char _heap_start[];
extern char _heap_end[];
extern char _estack[];
static char *heap_brk = _heap_start;
/* Set once the stack is painted, cleared when the run ends, so a watchdog
 * reset with it set is a hang (the loader also starts the app through a
 * watchdog reset). */
#define STACK_PAINTED       0x53544B21UL
static uint32_t stack_painted __attribute__((section(".noinit")));

unsigned int board_stack_used(void)
{
    const uint32_t *p = (const uint32_t *)_heap_end;

    while (p < (const uint32_t *)_estack && *p == STACK_FILL)
        p++;
    return (unsigned int)(_estack - (const char *)p);
}

unsigned int board_stack_size(void)
{
    return (unsigned int)(_estack - _heap_end);
}

unsigned int board_heap_used(void)
{
    return (unsigned int)(heap_brk - _heap_start);
}

static void stack_paint(void)
{
    uint32_t *p = (uint32_t *)_heap_end;
    uint32_t *top = (uint32_t *)__builtin_frame_address(0) - 32;

    while (p < top)
        *p++ = STACK_FILL;
}

static void wdt_write(uint32_t ctrl)
{
    ctrl |= WDT_CTRL & WDT_CTRL_FCD;
    WDT_CTRL = WDT_CTRL_KEY1 | ctrl;
    WDT_CTRL = WDT_CTRL_KEY2 | ctrl;
}

int board_watchdog_stop(void)
{
    uint32_t n = CLK_POLL_MAX;

    /* The disable needs the watchdog clock (CEN) to synchronize */
    wdt_write(WDT_CTRL & ~(WDT_CTRL_KEY_MASK | WDT_CTRL_EN));
    while ((WDT_CTRL & WDT_CTRL_EN) != 0 && --n != 0)
        ;
    if ((WDT_CTRL & WDT_CTRL_EN) != 0)
        return -1;
    stack_painted = 0;
    wdt_write(0);
    return 0;
}

void board_init(void)
{
    /* Read before painting: after a watchdog reset the paint from the run
     * that hung is still there (the factory loader runs in between and may
     * use some of the top of RAM). */
    int wdt_reset = (PM_RCAUSE & PM_RCAUSE_WDT) != 0 &&
        stack_painted == STACK_PAINTED;
    unsigned int prev_used = board_stack_used();
    int wdt_on = 0;

#ifndef UC3_WDT_PSEL
    /* A part with the WDTAUTO fuse cleared, or an entry that skips the
     * factory loader's disable, starts with the watchdog counting; the
     * crystal startup and the long subtests would outlast it */
    if ((WDT_CTRL & WDT_CTRL_EN) != 0)
        wdt_on = board_watchdog_stop();
#endif
    clock_init();
    uart_init();
    if (wdt_on != 0)
        uc3_printf("The watchdog was running and did not stop: expect a "
                   "reset\n");
    if (!clock_on_dfll)
        uc3_printf("No DFLL lock to the 32 kHz crystal: on RC120M at a "
                   "measured %lu Hz\n", (unsigned long)cpu_hz);
    if (wdt_reset)
        uc3_printf("\nWatchdog reset: the previous run hung, its stack "
                   "high-water mark was %u of %u bytes\n", prev_used,
                   board_stack_size());
    stack_paint();
    /* A loader may leave COMPARE set, which resets COUNT on a match and
     * breaks the wrap extension in cycles() */
    __builtin_mtsr(SYSREG_COMPARE, 0);
#ifdef UC3_WDT_PSEL
    stack_painted = STACK_PAINTED;
    /* Timeout 2^(PSEL+1) RCSYS (115 kHz) cycles; PSEL 23 is about 146 s.
     * DAR: the reset leaves the watchdog off. */
    wdt_write(((uint32_t)UC3_WDT_PSEL << 8) | WDT_CTRL_CEN | WDT_CTRL_DAR |
        WDT_CTRL_EN);
#endif
}

/* COUNT wraps every 107 s at 40 MHz; extend it to 64 bits. The benchmark
 * reads the time far more often than that. */
static uint64_t cycles(void)
{
    static uint32_t last;
    static uint32_t high;
    uint32_t now = (uint32_t)__builtin_mfsr(SYSREG_COUNT);

    if (now < last)
        high++;
    last = now;
    return ((uint64_t)high << 32) | now;
}

double current_time(int reset)
{
    (void)reset;
    return (double)cycles() / (double)cpu_hz;
}

unsigned long board_time(unsigned long *t)
{
    unsigned long s = (unsigned long)(cycles() / cpu_hz);

    if (t != NULL)
        *t = s;
    return s;
}

/* Test-only seed: the UC3-L0 has no TRNG and the cycle counter is
 * predictable. Do not use this for anything but running the test. */
int board_rng_seed(unsigned char *out, unsigned int sz)
{
    unsigned int i;
    uint32_t x = (uint32_t)__builtin_mfsr(SYSREG_COUNT) | 1UL;

    for (i = 0; i < sz; i++) {
        x ^= (uint32_t)__builtin_mfsr(SYSREG_COUNT);
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        out[i] = (unsigned char)x;
    }
    return 0;
}

/* newlib's printf is about 9 KB of the 56 KB image. This one covers what the
 * wolfCrypt test and benchmark print (the Makefile maps printf and snprintf
 * here); floating point conversions are not printed (WOLFSSL_NO_FLOAT_FMT). */
typedef struct {
    char *buf;
    size_t size;
    size_t len;
    int console;
} fmt_ctx_t;

#define FMT_MAX_FIELD 256

static void fmt_put(fmt_ctx_t *ctx, char c)
{
    if (ctx->console) {
        if (c == '\n')
            uart_putc('\r');
        uart_putc(c);
    }
    else if (ctx->buf != NULL && ctx->len + 1 < ctx->size) {
        ctx->buf[ctx->len] = c;
    }
    ctx->len++;
}

static void fmt_pad(fmt_ctx_t *ctx, char c, int n)
{
    while (n-- > 0)
        fmt_put(ctx, c);
}

static void fmt_vformat(fmt_ctx_t *ctx, const char *fmt, va_list ap)
{
    static const char digits[] = "0123456789abcdef0123456789ABCDEF";
    char num[24];
    const char *s;
    unsigned long long v;
    int left, zero, width, prec, lng, neg, base, upper, n, slen, pz;

    while (*fmt != '\0') {
        if (*fmt != '%') {
            fmt_put(ctx, *fmt++);
            continue;
        }
        fmt++;
        left = zero = 0;
        for (;; fmt++) {
            if (*fmt == '-')
                left = 1;
            else if (*fmt == '0')
                zero = 1;
            else if (*fmt != ' ' && *fmt != '+' && *fmt != '#')
                break;
        }
        width = 0;
        if (*fmt == '*') {
            width = va_arg(ap, int);
            if (width < 0) {
                left = 1;
                width = (width < -FMT_MAX_FIELD) ? FMT_MAX_FIELD : -width;
            }
            fmt++;
        }
        while (*fmt >= '0' && *fmt <= '9') {
            if (width < FMT_MAX_FIELD)
                width = width * 10 + (*fmt - '0');
            fmt++;
        }
        if (width > FMT_MAX_FIELD)
            width = FMT_MAX_FIELD;
        prec = -1;
        if (*fmt == '.') {
            fmt++;
            prec = 0;
            if (*fmt == '*') {
                prec = va_arg(ap, int);
                fmt++;
            }
            while (*fmt >= '0' && *fmt <= '9') {
                if (prec < FMT_MAX_FIELD)
                    prec = prec * 10 + (*fmt - '0');
                fmt++;
            }
            if (prec > FMT_MAX_FIELD)
                prec = FMT_MAX_FIELD;
        }
        lng = 0;
        while (*fmt == 'h' || *fmt == 'l' || *fmt == 'z' || *fmt == 'j' ||
                *fmt == 't' || *fmt == 'L') {
            if (*fmt == 'l' || *fmt == 'j')
                lng++;
            fmt++;
        }

        neg = 0;
        base = 10;
        upper = 0;
        switch (*fmt) {
            case 'd':
            case 'i':
                if (lng >= 2) {
                    long long x = va_arg(ap, long long);
                    neg = (x < 0);
                    v = neg ? 0ULL - (unsigned long long)x :
                        (unsigned long long)x;
                }
                else {
                    long x = (lng == 1) ? va_arg(ap, long) : va_arg(ap, int);
                    neg = (x < 0);
                    v = neg ? 0UL - (unsigned long)x : (unsigned long)x;
                }
                break;
            case 'X':
                upper = 16;
                /* fall through */
            case 'x':
            case 'p':
                base = 16;
                /* fall through */
            case 'o':
                if (*fmt == 'o')
                    base = 8;
                /* fall through */
            case 'u':
                if (*fmt == 'p')
                    v = (unsigned long)va_arg(ap, void *);
                else if (lng >= 2)
                    v = va_arg(ap, unsigned long long);
                else if (lng == 1)
                    v = va_arg(ap, unsigned long);
                else
                    v = va_arg(ap, unsigned int);
                break;
            case 'c':
                fmt_pad(ctx, ' ', left ? 0 : width - 1);
                fmt_put(ctx, (char)va_arg(ap, int));
                fmt_pad(ctx, ' ', left ? width - 1 : 0);
                fmt++;
                continue;
            case 's':
                s = va_arg(ap, const char *);
                if (s == NULL)
                    s = "(null)";
                for (slen = 0; (prec < 0 || slen < prec) && s[slen] != '\0';
                        slen++)
                    ;
                fmt_pad(ctx, ' ', left ? 0 : width - slen);
                for (n = 0; n < slen; n++)
                    fmt_put(ctx, s[n]);
                fmt_pad(ctx, ' ', left ? width - slen : 0);
                fmt++;
                continue;
            case 'e':
            case 'E':
            case 'f':
            case 'g':
            case 'G':
                (void)va_arg(ap, double);
                fmt_put(ctx, '?');
                fmt++;
                continue;
            case '\0':
                continue;
            default:
                fmt_put(ctx, *fmt++);
                continue;
        }
        fmt++;

        n = 0;
        do {
            num[n++] = digits[upper + (int)(v % (unsigned)base)];
            v /= (unsigned)base;
        } while (v != 0 && n < (int)sizeof(num));
        pz = (prec > n) ? prec - n : 0;
        slen = n + pz + neg;
        if (zero && !left && prec < 0) {
            if (neg)
                fmt_put(ctx, '-');
            fmt_pad(ctx, '0', width - slen);
        }
        else {
            fmt_pad(ctx, ' ', left ? 0 : width - slen);
            if (neg)
                fmt_put(ctx, '-');
        }
        fmt_pad(ctx, '0', pz);
        while (n > 0)
            fmt_put(ctx, num[--n]);
        fmt_pad(ctx, ' ', left ? width - slen : 0);
    }
}

int uc3_printf(const char *fmt, ...)
{
    fmt_ctx_t ctx = { NULL, 0, 0, 1 };
    va_list ap;

    va_start(ap, fmt);
    fmt_vformat(&ctx, fmt, ap);
    va_end(ap);
    return (int)ctx.len;
}

/* Called from the exception table in startup.S on a fresh stack. idx is the
 * handler offset from EVBA divided by 4. */
void uc3_exception(uint32_t idx, uint32_t pc, uint32_t sr, uint32_t ecr,
    uint32_t bear)
{
    uc3_fault[0] = idx;
    uc3_fault[1] = ecr;
    uc3_fault[2] = pc;
    uc3_fault[3] = sr;
    uc3_fault[4] = bear;
    (void)board_watchdog_stop();
    if (!console_up) {
        for (;;) {
        }
    }
    uc3_printf("\nException %u: ECR %u PC 0x%08lx SR 0x%08lx BEAR 0x%08lx\n",
        (unsigned int)idx, (unsigned int)ecr, (unsigned long)pc,
        (unsigned long)sr, (unsigned long)bear);
    uc3_printf("Stack high-water mark %u of %u bytes, heap reserved %u "
        "bytes\n",
        board_stack_used(), board_stack_size(), board_heap_used());
    for (;;) {
    }
}

int uc3_snprintf(char *buf, size_t size, const char *fmt, ...)
{
    fmt_ctx_t ctx;
    va_list ap;

    ctx.buf = buf;
    ctx.size = size;
    ctx.len = 0;
    ctx.console = 0;
    va_start(ap, fmt);
    fmt_vformat(&ctx, fmt, ap);
    va_end(ap);
    if (buf != NULL && size > 0)
        buf[(ctx.len < size) ? ctx.len : size - 1] = '\0';
    return (int)ctx.len;
}

int _write(int fd, const char *buf, int len)
{
    int i;

    (void)fd;
    for (i = 0; i < len; i++) {
        if (buf[i] == '\n')
            uart_putc('\r');
        uart_putc(buf[i]);
    }
    return len;
}

void *_sbrk(ptrdiff_t incr)
{
    char *prev = heap_brk;

    if (incr > _heap_end - heap_brk || incr < _heap_start - heap_brk) {
        errno = ENOMEM;
        return (void *)-1;
    }
    heap_brk += incr;
    return prev;
}

int _close(int fd) { (void)fd; return -1; }
int _fstat(int fd, struct stat *st) { (void)fd; st->st_mode = S_IFCHR; return 0; }
int _isatty(int fd) { (void)fd; return 1; }
int _lseek(int fd, int off, int dir) { (void)fd; (void)off; (void)dir; return 0; }
int _read(int fd, char *buf, int len) { (void)fd; (void)buf; (void)len; return 0; }
int _getpid(void) { return 1; }
int _kill(int pid, int sig) { (void)pid; (void)sig; errno = EINVAL; return -1; }

void _exit(int status)
{
    (void)status;
    for (;;)
        ;
}
