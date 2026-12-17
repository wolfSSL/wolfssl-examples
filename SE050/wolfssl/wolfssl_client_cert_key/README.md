# wolfSSL SSL/TLS Client Demo Application with Cert and Private Key in SE050

This demo application runs a wolfSSL TLS example client. It connects to the
main wolfSSL example server (distributed with wolfSSL proper).

This example client uses SE050-based cryptography inside the module where
supported. It also loads a client certificate and private RSA or ECC key into
the SE050 module. The certificate is extracted back out to be loaded into
wolfSSL context when needed. The private key is left in the SE050 module and
associated private key operations are done inside the SE050 using the matching
SE050 key ID.

If looking for a more simple example that does not load the client certificate
and private key into the SE050 module, see the wolfSSL client demo located up a
directory below, or read the associated
[README.md](../wolfssl_client/README.md) for that demo.

```
wolfssl_client/wolfssl_client.c
```

## Building the Demo

Before building this demo, follow initial setup instructions in the parent
[README.md](../../README.md).

The wolfSSL library linked against will need to have `-DWOLF_PRIVATE_KEY_ID`
defined when configuring/building the library. This enables the use of a
key ID with the SE050 through the wolfSSL SSL/TLS API. This should be added
to CFLAGS when doing ./configure (or preprocessor defines if not using
configure). For example, wolfSSL configuration used when testing this demo
on Raspberry Pi with an SE050 EdgeLock dev kit:

```
$ cd <wolfssl_directory>
$ ./configure --with-se050 --enable-certgen --disable-examples CFLAGS="-DSIZEOF_LONG_LONG=8 -DSE050_KEYID_START=0x0000FFFF -DWOLFSSL_SE050_NO_TRNG -DWOLF_PRIVATE_KEY_ID"
```

`-DSE050_KEYID_START=0x0000FFFF` is also required. This demo stores the client
key and certificate at key IDs `0x5002` and `0x5003` (RSA) or `0x5005` and
`0x5006` (ECC), and wolfSSL only allows keys and certificates to be inserted
at key IDs below `SE050_KEYID_START`, which defaults to 100. The demo does not
compile if the wolfSSL it is built against does not set it high enough, as
writing the credentials to the SE050 would fail (error -173). See the parent
[README.md](../../README.md) for details.

Compiling the middleware will also compile this demo application:

```
$ cd /home/pi/se_mw/simw-top_build/raspbian_native_se050_t1oi2c
$ cmake --build .
```

## Running the Demo

To run the demo, first start the wolfSSL example server. This demo client
assumes the server will be available at **127.0.0.1:11111**. The example
server will need to be started differently depending on how the SE050 demo
client has been configured (see source code for optional defines). The default
configuration uses ECC certs and keys, which require the wolfSSL example
server to be started with its ECC credentials:

```
$ cd <wolfssl_directory>
$ ./examples/server/server -c ./certs/server-ecc.pem -k ./certs/ecc-key.pem \
    -A ./certs/client-ecc-cert.pem
```

If the SE050 client demo has been configured to use RSA certs and keys, by
adding `-DEXAMPLE_USE_RSA=1` to the compiler flags when building the demo, then
the wolfSSL example server should be started with its default credentials:

```
$ cd <wolfssl_directory>
$ ./examples/server/server
```

The RSA configuration also needs the wolfSSL library that the demo links
against to be built without RSA-PSS and TLS 1.3, by adding
`--disable-rsapss --disable-tls13` to the `./configure` line above. wolfSSL
cannot make an RSA-PSS signature with an RSA private key that is held in the
SE050. RSA-PSS is what TLS 1.3 uses to authenticate an RSA client certificate,
and TLS 1.2 uses it as well when it is compiled in. Without those options
`wolfSSL_connect()` would fail with `BAD_PADDING_E` (-193), so the demo does
not compile. The ECC configuration has no such restriction and works with TLS
1.3.

Then, to run this demo:

```
$ cd /home/pi/se_mw/simw-top_build/raspbian_native_se050_t1oi2c/bin
$ ./wolfssl_client_cert_key
```

The demo can be configured to load and use the client certificate from the
SE050 after loading in with the `EXAMPLE_READ_CERT_FROM_SE050` define.

On successful run, output similar to the following will print out:

```
App   :INFO :PlugAndTrust_v04.07.01_20250519
App   :INFO :Running ./wolfssl_client_cert_key
App   :INFO :If you want to over-ride the selection, use ENV=EX_SSS_BOOT_SSS_PORT or pass in command line arguments.
sss   :INFO :atr (Len=35)
      00 A0 00 00    03 96 04 03    E8 00 FE 02    0B 03 E8 08
      01 00 00 00    00 64 00 00    0A 4A 43 4F    50 34 20 41
      54 50 4F
sss   :WARN :Communication channel is Plain.
sss   :WARN :!!!Not recommended for production use.!!!
App   :INFO :------------------------------------------------------------------
App   :INFO :wolfSSL example client
App   :INFO :Using ECC certs/keys inside SE050
App   :INFO :------------------------------------------------------------------
App   :INFO :Running wc_se050_set_config()
App   :INFO :SE050 config successfully set in wolfSSL
App   :INFO :Inserted ECC private key into SE050 key ID: 0x00005005

App   :INFO :Inserted ECC certificate into SE050 key ID: 0x00005006

App   :INFO :Created and configured socket
App   :INFO :Socket connected
App   :INFO :Created WOLFSSL_CTX
App   :INFO :Loaded client private key into CTX
App   :INFO :Created new WOLFSSL
App   :INFO :Set wolfSSL fd
sss   :WARN :nxEnsure:'ret == SM_OK' failed. At Line:7839 Function:sss_se05x_TXn
sss   :WARN :APDU Transaction Error: Conditions not satisfied (0x6985)

sss   :WARN :Could not delete Key id FFFF
sss   :WARN :nxEnsure:'ret == SM_OK' failed. At Line:7839 Function:sss_se05x_TXn
sss   :WARN :APDU Transaction Error: Conditions not satisfied (0x6985)

sss   :WARN :Could not delete Key id 10000
sss   :WARN :nxEnsure:'ret == SM_OK' failed. At Line:7839 Function:sss_se05x_TXn
sss   :WARN :APDU Transaction Error: Conditions not satisfied (0x6985)

sss   :WARN :Could not delete Key id 10001
sss   :WARN :nxEnsure:'ret == SM_OK' failed. At Line:7839 Function:sss_se05x_TXn
sss   :WARN :APDU Transaction Error: Conditions not satisfied (0x6985)

sss   :WARN :Could not delete Key id 10002
App   :INFO :Sending message to server: GET /index.html HTTP/1.0



App   :INFO :wolfSSL_write sent 28 bytes
App   :INFO :Server response: I hear you fa shizzle!

App   :INFO :TLS shutdown not complete
App   :INFO :TLS shutdown complete
App   :INFO :Erased ECC private key, key ID: 0x00005005
App   :INFO :Erased ECC certificate, key ID: 0x00005006
App   :INFO :Done with sample app
App   :INFO :ex_sss Finished
```

## Demo Notes

It is expected to see warning messages in the console log about failures to
delete key ids. wolfCrypt internally tries to delete temporary/test keys,
and if those keys have not been stored in the SE050 the debug logs will show
these messages.

See the source code of the demo for more notes about wolfSSL API usage.

