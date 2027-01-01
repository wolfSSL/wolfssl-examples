# wolfCrypt on the AVR32 UC3-L0 Xplained

Bare-metal wolfCrypt test and benchmark for the Atmel (Microchip) AT32UC3L064 on the UC3-L0 Xplained board. The AT32UC3L064 is an AVR32 UC3 core, big-endian, with 64 KB of flash and 16 KB of SRAM. The image runs from flash at `0x80002000`, after the factory UART bootloader, at 40 MHz from DFLL0 at 80 MHz, locked to the board's 32.768 kHz crystal. Each lock is checked with the frequency meter (FREQM) against the crystal, and a DFLL more than 1% off is restarted, up to 4 tries. If the crystal does not start or the DFLL never measures right, the image stays on the internal RC120M oscillator divided by 4 and prints a warning; the console and the benchmark times then use the measured RC120M rate. Output goes to USART2, which the board controller bridges to its USB CDC port, at 57600 8N1.

A full wolfCrypt test does not fit in 56 KB, so the example builds one algorithm group per image. The test image runs that group's tests from `wolfcrypt/test/test.c` (built with `WC_TEST_EXPORT_SUBTESTS`) and the benchmark image runs `benchmark_test()`. wolfCrypt keeps SHA-256 in every group (its hash code needs one hash) and HMAC-SHA256 in all but `ecc384`, so the `sha3` and `aes` benchmarks report those too.

| Group | Algorithms | Test | Benchmark |
|-------|------------|------|-----------|
| `sha2` | SHA-256, SHA-384, SHA-512, HMAC | 33.5 KB | 22.1 KB |
| `sha3` | SHA3-224/256/384/512, SHAKE128, SHAKE256 | 34.5 KB | 24.6 KB |
| `aes` | AES-128/192/256 CBC, CTR, GCM | 37.0 KB | 27.1 KB |
| `ed25519` | Ed25519, Curve25519, Hash-DRBG | 49.6 KB | 41.8 KB |
| `ecc` | ECDSA and ECDH P-256 (SP math, 32-bit C) | 55.6 KB | 49.8 KB |
| `ecc384` | ECDSA and ECDH P-384 (SP math, 32-bit C), SHA-384 | 53.1 KB | 54.6 KB |
| `mldsa44` | ML-DSA-44 verify, SHA-3 | 28.5 KB | 42.5 KB |

Sizes are flash (text plus initialized data) from `avr32-size`, built with `-Os` against wolfSSL master `ff76caf258`. The `ecc` and `ecc384` groups leave out the key export tests (`NO_ECC_KEY_EXPORT`), and `ecc384` also leaves out HMAC, to fit. The `mldsa44` group is verify only: ML-DSA-44 key generation does not fit in the 16 KB of SRAM.

## Requirements

- Microchip AVR32 GNU Toolchain 3.4.3 (GCC 4.4.7) for Linux, `avr32-gnu-toolchain-3.4.3.820-linux.any.x86_64.tar.gz`
- AVR32 device headers, `avr32-headers-6.2.0.742.zip`, unpacked into the toolchain's `avr32/include`
- wolfSSL; the `mldsa44` group needs master at `ff76caf258` or later

The toolchain's binutils assert in a non-C locale; the Makefile exports `LC_ALL=C`.

## Building

```sh
make                      # GROUP=sha2: Build-sha2/wolfcrypt_test.hex and wolfcrypt_bench.hex
make GROUP=ecc            # one group, in Build-ecc/
make all-groups           # every group
make WOLFSSL_ROOT=/path/to/wolfssl AVR32_GCC_PATH=/path/to/avr32-gnu-toolchain-linux_x86_64
```

`WOLFSSL_ROOT` defaults to `../../../wolfssl` and `AVR32_GCC_PATH` to `~/Projects/tools/avr32/avr32-gnu-toolchain-linux_x86_64`.

## Running

Program `wolfcrypt_test.hex` or `wolfcrypt_bench.hex`; the Intel HEX files carry the `0x80002000` load address. With the factory bootloader, hold SW0 while plugging in USB to enter it, then use Atmel FLIP's BatchISP:

```sh
batchisp -device AT32UC3L064 -hardware RS232 -port COMx -baudrate 115200 \
    -operation erase f memory flash blankcheck loadbuffer Build-sha2/wolfcrypt_test.hex \
    program verify start reset 0
```

A JTAG programmer (AVR ONE!, JTAGICE mkII, Atmel-ICE) works as well, but a JTAG chip erase also removes the factory bootloader at `0x80000000`, which starts the image at `0x80002000`: erase and program only the pages from `0x80002000`, or program the bootloader back. Open the board's USB CDC port at 57600 8N1 to see the output.

## Results

Each test line ends with the stack high-water mark and the heap reserved so far (newlib keeps freed blocks, so it never goes down), for example `ECC          test passed (stack 1008 of 6144, heap reserved 4384)`. All the groups pass on a UC3-L0 Xplained. Benchmark on the same board, CPU at 40 MHz from the crystal-locked DFLL:

| Algorithm | Result |
|-----------|--------|
| SHA-256 | 275 KiB/s |
| SHA-512 | 149 KiB/s |
| SHA3-256 | 119 KiB/s |
| AES-128-CBC encrypt / decrypt | 70 / 51 KiB/s |
| AES-128-CTR | 70 KiB/s |
| AES-128-GCM (`GCM_SMALL`) | 10.6 KiB/s |
| Curve25519 agree | 1671 ms |
| Ed25519 sign / verify | 1763 / 3568 ms |
| ECDH P-256 agree | 742 ms |
| ECDSA P-256 sign / verify | 803 / 1496 ms |
| ECDH P-384 agree | 2069 ms |
| ECDSA P-384 sign / verify | 2347 / 4238 ms |
| ML-DSA-44 verify | 157 ms |

The times assume the DFLL stays at 80 MHz after it locks. On Rev. B silicon, SCIF erratum 11 allows the closed-loop DFLL to drift by up to 20% later on, which would skew both the times and the console baud rate; no drift was seen on the board used here.

## Faults

The exception table in `startup.S` hands every exception to `uc3_exception()` in `board.c`, which prints the exception number, the cause (ECR), the faulting PC and SR, BEAR, and the stack use and reserved heap, then stops. Look the PC up with `avr32-addr2line -e Build-<group>/wolfcrypt_test.elf <PC>`. ECR 13 and 14 are misaligned reads and writes, which the UC3 does not allow.

Build with `EXTRA_CFLAGS=-DUC3_WDT_PSEL=23` to arm the watchdog (about 146 s) for a run that hangs without an exception: after the watchdog reset the image prints the previous run's stack high-water mark. Leave it out for the `ed25519` test, which runs longer than that. Without it, the image stops a watchdog that is already running at entry (for example on a part with the WDTAUTO fuse cleared) and warns if it does not stop.

## Notes

- `board.c` seeds the Hash-DRBG from the CPU cycle counter. The UC3-L0 has no TRNG, and this seed is predictable: it is only good enough to run the tests.
- `board.c` carries a small `printf`/`snprintf` (newlib's costs about 9 KB). It prints integers and strings; floating point conversions print `?` (`WOLFSSL_NO_FLOAT_FMT`).
- GCC 4.4 has no `__BYTE_ORDER__`, so `user_settings.h` sets `BIG_ENDIAN_ORDER` itself. It also sets `WOLFSSL_SP_INT_DIGIT_ALIGN`: without it the big-endian `sp_read_unsigned_bin()` reads words from unaligned byte buffers.
- The 16 KB of SRAM holds the data, a 6 KB stack (`STACK_SIZE` in `linker.ld`; 3 KB for `mldsa44`, set in the Makefile) and the heap; `WOLFSSL_SMALL_STACK` puts large buffers on the heap.
