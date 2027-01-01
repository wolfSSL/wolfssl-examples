/* user_settings.h
 *
 * wolfCrypt configuration for the AT32UC3L064 (UC3-L0 Xplained) test and
 * benchmark. The part has 64 KB of flash and 16 KB of SRAM, so one algorithm
 * group is built per image: the Makefile sets one of UC3_GROUP_SHA2,
 * UC3_GROUP_SHA3, UC3_GROUP_AES, UC3_GROUP_ED25519, UC3_GROUP_ECC,
 * UC3_GROUP_ECC384 or UC3_GROUP_MLDSA44.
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

#ifndef WOLFSSL_USER_SETTINGS_H
#define WOLFSSL_USER_SETTINGS_H

#if !defined(UC3_GROUP_SHA2) && !defined(UC3_GROUP_SHA3) && \
    !defined(UC3_GROUP_AES) && !defined(UC3_GROUP_ED25519) && \
    !defined(UC3_GROUP_ECC) && !defined(UC3_GROUP_ECC384) && \
    !defined(UC3_GROUP_MLDSA44)
    #define UC3_GROUP_SHA2
#endif

/* Platform. AVR32 is big-endian, and GCC 4.4 has no __BYTE_ORDER__ for
 * settings.h to detect it from. */
#define BIG_ENDIAN_ORDER
#define WOLFCRYPT_ONLY
#define SINGLE_THREADED
#define NO_FILESYSTEM
#define NO_WRITEV
#define NO_MAIN_DRIVER
#define WOLFSSL_USER_IO
#define WOLFSSL_GENERAL_ALIGNMENT 4
/* The UC3 traps unaligned word loads; settings.h sets this for MIPS, SPARC
 * and ARM only, and sp_read_unsigned_bin() casts bytes to words without it
 * on big-endian targets. */
#define WOLFSSL_SP_INT_DIGIT_ALIGN
#define SIZEOF_LONG 4
#define SIZEOF_LONG_LONG 8
#define WOLFSSL_NO_ASM
/* 16 KB of SRAM: large buffers go on the heap */
#define WOLFSSL_SMALL_STACK
/* 56 KB of flash for the whole image */
#define NO_ERROR_STRINGS
#define USE_SLOW_SHA256
#define USE_SLOW_SHA512

/* RNG: Hash-DRBG, only for the public key groups. The UC3-L0 has no TRNG;
 * board.c seeds from the cycle counter, which is NOT a secure entropy source
 * (test use only). */
#if defined(UC3_GROUP_ED25519) || defined(UC3_GROUP_ECC) || \
    defined(UC3_GROUP_ECC384) || defined(UC3_GROUP_MLDSA44)
    #define HAVE_HASHDRBG
    extern int board_rng_seed(unsigned char *out, unsigned int sz);
    #define CUSTOM_RAND_GENERATE_SEED board_rng_seed
#else
    #define WC_NO_RNG
#endif

/* Time */
#define WOLFSSL_USER_CURRTIME
extern unsigned long board_time(unsigned long *t);
#define XTIME board_time
#define NO_ASN_TIME

/* Test and benchmark */
#define BENCH_EMBEDDED
#define WOLFSSL_NO_FLOAT_FMT

#ifdef UC3_GROUP_SHA2
    #define WOLFSSL_SHA384
    #define WOLFSSL_SHA512
    #define WOLFSSL_NOSHA512_224
    #define WOLFSSL_NOSHA512_256
#endif

#ifdef UC3_GROUP_SHA3
    #define WOLFSSL_SHA3
    #define WOLFSSL_SHA3_SMALL
    #define WOLFSSL_SHAKE128
    #define WOLFSSL_SHAKE256
#endif

#ifdef UC3_GROUP_AES
    #define WOLFSSL_AES_SMALL_TABLES
    #define HAVE_AESGCM
    #define GCM_SMALL
    #define WOLFSSL_AES_COUNTER
    #define WOLFSSL_AES_DIRECT
#else
    #define NO_AES
    #define NO_AES_CBC
#endif

#ifdef UC3_GROUP_ED25519
    #define WOLFSSL_SHA512
    #define HAVE_ED25519
    #define HAVE_CURVE25519
    #define CURVED25519_SMALL
#endif

#ifdef UC3_GROUP_MLDSA44
    #define WOLFSSL_HAVE_MLDSA
    #define WOLFSSL_NO_ML_DSA_65
    #define WOLFSSL_NO_ML_DSA_87
    #define WOLFSSL_MLDSA_SMALL
    #define WOLFSSL_MLDSA_NO_LARGE_CODE
    #define WOLFSSL_MLDSA_VERIFY_SMALLEST_MEM
    /* Key generation runs out of the 16 KB of SRAM */
    #define WOLFSSL_MLDSA_VERIFY_ONLY
    #define WOLFSSL_SHA3
    #define WOLFSSL_SHA3_SMALL
    #define WOLFSSL_SHAKE128
    #define WOLFSSL_SHAKE256
#endif

#if defined(UC3_GROUP_ECC) || defined(UC3_GROUP_ECC384)
    #define HAVE_ECC
    #define ECC_USER_CURVES
    #define ECC_TIMING_RESISTANT
    #define WOLFSSL_SP_MATH
    #define WOLFSSL_HAVE_SP_ECC
    #define WOLFSSL_SP_SMALL
    #define SP_WORD_SIZE 32
#ifdef UC3_GROUP_ECC384
    #define HAVE_ECC384
    #define NO_ECC256
    #define WOLFSSL_SP_384
    #define WOLFSSL_SP_NO_256
    /* ECDSA rejects a digest longer than the largest hash built in */
    #define WOLFSSL_SHA384
    #define NO_HMAC
#else
    #define USE_CERT_BUFFERS_256
#endif
    /* The key export tests do not fit next to sign/verify and ECDH */
    #define NO_ECC_KEY_EXPORT
#else
    #define NO_BIG_INT
#endif

/* Disabled */
#define NO_RSA
#define NO_DH
#define NO_DSA
#define NO_DES3
#define NO_RC4
#define NO_MD4
#define NO_MD5
#define NO_SHA
#define NO_PSK
#define NO_PWDBASED
#define NO_OLD_TLS
#define NO_SIG_WRAPPER
#if !defined(UC3_GROUP_ECC) && !defined(UC3_GROUP_ECC384)
    #define NO_ASN
    #define NO_CODING
#endif

#endif /* WOLFSSL_USER_SETTINGS_H */
