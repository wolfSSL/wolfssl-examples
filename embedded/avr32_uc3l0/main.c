/* main.c
 *
 * wolfCrypt test or benchmark on the AT32UC3L064 (UC3-L0 Xplained).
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

#include <stdio.h>

#include <wolfssl/wolfcrypt/settings.h>
#include <wolfssl/wolfcrypt/wc_port.h>
#include <wolfcrypt/test/test.h>
#include <wolfcrypt/benchmark/benchmark.h>

#include "board.h"

#ifndef BENCH_APP
/* The full wolfcrypt_test() links every test it knows about, which does not
 * fit in 56 KB. Run the group's own tests from test.c instead
 * (WC_TEST_EXPORT_SUBTESTS); the linker drops the rest. */
typedef struct {
    const char *name;
    wc_test_ret_t (*fn)(void);
} uc3_test_t;

static const uc3_test_t uc3_tests[] = {
#ifdef UC3_GROUP_SHA2
    { "SHA-256", sha256_test },
    { "SHA-384", sha384_test },
    { "SHA-512", sha512_test },
    { "HMAC-SHA256", hmac_sha256_test },
    { "HMAC-SHA384", hmac_sha384_test },
    { "HMAC-SHA512", hmac_sha512_test },
#endif
#ifdef UC3_GROUP_SHA3
    { "SHA-3", sha3_test },
    { "SHAKE128", shake128_test },
    { "SHAKE256", shake256_test },
#endif
#ifdef UC3_GROUP_AES
    { "AES", aes_test },
    { "AES-CBC", aes_cbc_test },
#ifdef WOLFSSL_AES_192
    { "AES192", aes192_test },
#endif
#ifdef WOLFSSL_AES_256
    { "AES256", aes256_test },
#endif
    { "AES-CTR", aes_ctr_test },
    { "AES-GCM", aesgcm_test },
#endif
#ifdef UC3_GROUP_ED25519
    { "RANDOM", random_test },
    { "CURVE25519", curve25519_test },
    { "ED25519", ed25519_test },
#endif
#ifdef UC3_GROUP_ECC
    /* The DRBG test runs in the ed25519 group; it does not fit here */
    { "ECC", ecc_test },
#endif
#ifdef UC3_GROUP_ECC384
    { "ECC384", ecc_test },
#endif
#ifdef UC3_GROUP_MLDSA44
    { "ML-DSA-44", mldsa_test },
#endif
};

static int run_tests(void)
{
    unsigned int i;
    int fails = 0;

    for (i = 0; i < sizeof(uc3_tests) / sizeof(uc3_tests[0]); i++) {
        wc_test_ret_t r = uc3_tests[i].fn();

        printf("%-12s test %s", uc3_tests[i].name, (r == 0) ? "passed" : "FAILED");
        if (r != 0) {
            long code = (WC_TEST_RET_DEC_TAG(r) == WC_TEST_RET_TAG_EC) ?
                (long)WC_TEST_RET_DEC_EC(r) : (long)WC_TEST_RET_DEC_I(r);
            printf(" (%ld, line %ld)", code, (long)WC_TEST_RET_DEC_LN(r));
            fails++;
        }
        printf(" (stack %u of %u, heap reserved %u)\n", board_stack_used(),
            board_stack_size(), board_heap_used());
    }
    return (fails == 0) ? 0 : -1;
}
#endif

int main(void)
{
    int ret;

    board_init();
    printf("\nwolfCrypt on AT32UC3L064 (AVR32 UC3), group %s\n", UC3_GROUP_NAME);

    ret = wolfCrypt_Init();
    if (ret == 0) {
#ifdef BENCH_APP
        ret = benchmark_test(NULL);
#else
        ret = run_tests();
#endif
        wolfCrypt_Cleanup();
    }
    if (board_watchdog_stop() != 0)
        printf("Watchdog did not stop: expect a reset\n");
    printf("%s: %d\n", (ret == 0) ? "Done" : "Failed", ret);
    return ret;
}
