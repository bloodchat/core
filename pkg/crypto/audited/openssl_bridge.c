/* OpenSSL bridge for Crypto.Audited.
 *
 * Blood slices arrive as (pointer, length) and an empty slice may be NULL, so
 * every fixed length is checked here and empty inputs never reach OpenSSL as
 * NULL where it would treat that as "not set".
 *
 * Every function returns 0 on success. On failure it clears any secret output it
 * may have written, frees every OpenSSL object and drops the errors it queued.
 * Nothing falls back to another implementation. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <openssl/bn.h>
#include <openssl/core_names.h>
#include <openssl/crypto.h>
#include <openssl/ec.h>
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/kdf.h>
#include <openssl/params.h>
#include <openssl/rand.h>

#if !OPENSSL_VERSION_PREREQ(3, 5)
#error "Crypto.Audited needs OpenSSL 3.5 or newer"
#endif

enum { BC_OK = 0, BC_FAILED = -1, BC_INVALID_KEY = 1 };
enum { KEY = 32, NONCE = 12, TAG = 16, SIGNATURE = 64, HASH = 32 };
enum { KEM_PUBLIC = 1184, KEM_SECRET = 2400, KEM_CIPHERTEXT = 1088, KEM_SHARED = 32 };

/* The library loaded at run time can be older than the headers. The queued
 * placeholder proves that this thread can record errors, which no_errors needs. */
static int begin(void) {
    if (OpenSSL_version_num() < 0x30500000UL) return 0;
    ERR_raise(ERR_LIB_USER, ERR_R_OPERATION_FAIL);
    return ERR_set_mark() == 1;
}

/* OpenSSL's Argon2id and ML-KEM decapsulation can report success with a wrong
 * result when a step inside them fails, for example for lack of memory. Only
 * the error queue shows it. */
static int no_errors(void) {
    return ERR_count_to_mark() == 0;
}

static int finish(int ok, unsigned char *out, size_t len) {
    if (!ok && len != 0) OPENSSL_cleanse(out, len);
    ERR_pop_to_mark();
    ERR_pop();
    return ok ? BC_OK : BC_FAILED;
}

static const unsigned char *bytes(const uint8_t *data, size_t len) {
    static const unsigned char empty[1] = {0};
    return len != 0 ? data : empty;
}

int bc_ossl_random(uint8_t *out, size_t len) {
    if (!begin()) return BC_FAILED;
    int ok = len == 0 || RAND_priv_bytes_ex(NULL, out, len, 0) == 1;
    return finish(ok, out, len);
}

/* X25519 and Ed25519 */

static int public_key(const char *type, uint8_t *pk, size_t p, const uint8_t *sk, size_t s) {
    if (p != KEY || s != KEY || !begin()) return BC_FAILED;
    size_t n = KEY;
    EVP_PKEY *key = EVP_PKEY_new_raw_private_key_ex(NULL, type, NULL, sk, KEY);
    int ok = key != NULL && EVP_PKEY_get_raw_public_key(key, pk, &n) == 1 && n == KEY;
    EVP_PKEY_free(key);
    return finish(ok, pk, KEY);
}

int bc_ossl_x25519_public(uint8_t *pk, size_t p, const uint8_t *sk, size_t s) {
    return public_key("X25519", pk, p, sk, s);
}

int bc_ossl_ed25519_public(uint8_t *pk, size_t p, const uint8_t *sk, size_t s) {
    return public_key("ED25519", pk, p, sk, s);
}

/* EVP_PKEY_derive fails when a low-order peer gives an all-zero secret. */
int bc_ossl_x25519(uint8_t *ss, size_t l, const uint8_t *sk, size_t s,
                   const uint8_t *peer, size_t p) {
    if (l != KEY || s != KEY || p != KEY || !begin()) return BC_FAILED;
    size_t n = KEY;
    EVP_PKEY *own = EVP_PKEY_new_raw_private_key_ex(NULL, "X25519", NULL, sk, KEY);
    EVP_PKEY *other = EVP_PKEY_new_raw_public_key_ex(NULL, "X25519", NULL, peer, KEY);
    EVP_PKEY_CTX *ctx = own != NULL ? EVP_PKEY_CTX_new_from_pkey(NULL, own, NULL) : NULL;
    int ok = ctx != NULL && other != NULL
        && EVP_PKEY_derive_init(ctx) == 1
        && EVP_PKEY_derive_set_peer(ctx, other) == 1
        && EVP_PKEY_derive(ctx, ss, &n) == 1 && n == KEY;
    EVP_PKEY_CTX_free(ctx);
    EVP_PKEY_free(other);
    EVP_PKEY_free(own);
    return finish(ok, ss, KEY);
}

int bc_ossl_ed25519_sign(uint8_t *sig, size_t g, const uint8_t *sk, size_t s,
                         const uint8_t *msg, size_t m) {
    if (g != SIGNATURE || s != KEY || !begin()) return BC_FAILED;
    size_t n = SIGNATURE;
    EVP_PKEY *key = EVP_PKEY_new_raw_private_key_ex(NULL, "ED25519", NULL, sk, KEY);
    EVP_MD_CTX *ctx = EVP_MD_CTX_new();
    int ok = key != NULL && ctx != NULL
        && EVP_DigestSignInit_ex(ctx, NULL, NULL, NULL, NULL, key, NULL) == 1
        && EVP_DigestSign(ctx, sig, &n, bytes(msg, m), m) == 1 && n == SIGNATURE;
    EVP_MD_CTX_free(ctx);
    EVP_PKEY_free(key);
    return finish(ok, sig, SIGNATURE);
}

/* OpenSSL verifies with any key that decodes to a curve point. With a
 * small-order key anyone can produce valid signatures, and a non-canonical key
 * is a second encoding of the same key, so refuse both first. The comparisons
 * ignore the sign bit. Keys are public: variable time is fine. */
static int usable_ed25519_key(const uint8_t pk[KEY]) {
    static const uint8_t small_order[][KEY] = {
        /* y = 0, order 4 */
        {0},
        /* y = 1, order 1 */
        {1},
        /* order 8 */
        {0x26, 0xe8, 0x95, 0x8f, 0xc2, 0xb2, 0x27, 0xb0, 0x45, 0xc3, 0xf4,
         0x89, 0xf2, 0xef, 0x98, 0xf0, 0xd5, 0xdf, 0xac, 0x05, 0xd3, 0xc6,
         0x33, 0x39, 0xb1, 0x38, 0x02, 0x88, 0x6d, 0x53, 0xfc, 0x05},
        {0xc7, 0x17, 0x6a, 0x70, 0x3d, 0x4d, 0xd8, 0x4f, 0xba, 0x3c, 0x0b,
         0x76, 0x0d, 0x10, 0x67, 0x0f, 0x2a, 0x20, 0x53, 0xfa, 0x2c, 0x39,
         0xcc, 0xc6, 0x4e, 0xc7, 0xfd, 0x77, 0x92, 0xac, 0x03, 0x7a},
    };
    uint8_t y[KEY];
    memcpy(y, pk, KEY);
    y[KEY - 1] &= 0x7f;
    for (size_t i = 0; i < sizeof small_order / sizeof small_order[0]; i++) {
        if (memcmp(y, small_order[i], KEY) == 0) return 0;
    }
    /* Refuse y >= p - 1: p - 1 has order 2, the rest are not canonical. */
    if (y[KEY - 1] != 0x7f || y[0] < 0xec) return 1;
    for (size_t i = 1; i < KEY - 1; i++) {
        if (y[i] != 0xff) return 1;
    }
    return 0;
}

/* OpenSSL also accepts an honest key with a small-order point added to it.
 * Multiplying by the prime order L gives infinity only without that part.
 * The EC functions don't know Ed25519, so this uses the same curve in
 * Weierstrass form: x = (1 + y) / (1 - y) + A / 3, with A = 486662. The sign
 * bit does not matter. Any error refuses the key. */
static int prime_order_ed25519_key(const uint8_t pk[KEY]) {
    static const char p_hex[] = "7fffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffed";
    static const char a_hex[] = "2aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa984914a144";
    static const char b_hex[] = "7b425ed097b425ed097b425ed097b425ed097b425ed097b4260b5e9c7710c864";
    static const char shift_hex[] = "2aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaad2451";
    static const char l_hex[] = "1000000000000000000000000000000014def9dea2f79cd65812631a5cf5d3ed";
    uint8_t y[KEY];
    memcpy(y, pk, KEY);
    y[KEY - 1] &= 0x7f;
    BN_CTX *bn = BN_CTX_new();
    if (bn == NULL) return 0;
    BN_CTX_start(bn);
    BIGNUM *p = BN_CTX_get(bn), *a = BN_CTX_get(bn), *b = BN_CTX_get(bn);
    BIGNUM *shift = BN_CTX_get(bn), *l = BN_CTX_get(bn);
    BIGNUM *one = BN_CTX_get(bn), *divisor = BN_CTX_get(bn), *x = BN_CTX_get(bn);
    EC_GROUP *curve = NULL;
    EC_POINT *point = NULL, *product = NULL;
    /* Once BN_CTX_get fails, every later call fails too. */
    int ok = x != NULL && BN_hex2bn(&p, p_hex) != 0 && BN_hex2bn(&a, a_hex) != 0
        && BN_hex2bn(&b, b_hex) != 0 && BN_hex2bn(&shift, shift_hex) != 0
        && BN_hex2bn(&l, l_hex) != 0 && BN_one(one) == 1
        && BN_lebin2bn(y, KEY, x) != NULL
        && BN_mod_sub(divisor, one, x, p, bn) == 1
        && BN_mod_inverse(divisor, divisor, p, bn) != NULL
        && BN_mod_add(x, x, one, p, bn) == 1
        && BN_mod_mul(x, x, divisor, p, bn) == 1
        && BN_mod_add(x, x, shift, p, bn) == 1
        && (curve = EC_GROUP_new_curve_GFp(p, a, b, bn)) != NULL
        && (point = EC_POINT_new(curve)) != NULL
        && (product = EC_POINT_new(curve)) != NULL
        && EC_POINT_set_compressed_coordinates(curve, point, x, 0, bn) == 1
        && EC_POINT_mul(curve, product, NULL, point, l, bn) == 1
        && EC_POINT_is_at_infinity(curve, product) == 1;
    EC_POINT_free(product);
    EC_POINT_free(point);
    EC_GROUP_free(curve);
    BN_CTX_end(bn);
    BN_CTX_free(bn);
    return ok;
}

int bc_ossl_ed25519_verify(const uint8_t *pk, size_t p, const uint8_t *msg, size_t m,
                           const uint8_t *sig, size_t g) {
    if (p != KEY || g != SIGNATURE || !usable_ed25519_key(pk) || !begin()) return BC_FAILED;
    EVP_PKEY *key = EVP_PKEY_new_raw_public_key_ex(NULL, "ED25519", NULL, pk, KEY);
    EVP_MD_CTX *ctx = EVP_MD_CTX_new();
    int ok = key != NULL && ctx != NULL
        && EVP_DigestVerifyInit_ex(ctx, NULL, NULL, NULL, NULL, key, NULL) == 1
        && EVP_DigestVerify(ctx, sig, SIGNATURE, bytes(msg, m), m) == 1
        && prime_order_ed25519_key(pk);
    EVP_MD_CTX_free(ctx);
    EVP_PKEY_free(key);
    return finish(ok, NULL, 0);
}

/* ML-KEM-768, raw FIPS 203 encodings */

static const char mlkem[] = "ML-KEM-768";

/* Tells a refused key apart from an OpenSSL without ML-KEM. */
static int mlkem_available(void) {
    EVP_KEYMGMT *type = EVP_KEYMGMT_fetch(NULL, mlkem, NULL);
    int found = type != NULL;
    EVP_KEYMGMT_free(type);
    return found;
}

int bc_ossl_mlkem768_keygen(uint8_t *pk, size_t p, uint8_t *sk, size_t s) {
    if (p != KEM_PUBLIC || s != KEM_SECRET || !begin()) return BC_FAILED;
    size_t pn = KEM_PUBLIC, sn = KEM_SECRET;
    EVP_PKEY *key = EVP_PKEY_Q_keygen(NULL, NULL, mlkem);
    int ok = key != NULL
        && EVP_PKEY_get_raw_public_key(key, pk, &pn) == 1 && pn == KEM_PUBLIC
        && EVP_PKEY_get_raw_private_key(key, sk, &sn) == 1 && sn == KEM_SECRET;
    EVP_PKEY_free(key);
    return finish(ok, sk, KEM_SECRET);
}

/* Loading a public key runs the FIPS 203 modulus check. */
int bc_ossl_mlkem768_encap(uint8_t *ct, size_t c, uint8_t *ss, size_t l,
                           const uint8_t *pk, size_t p) {
    if (c != KEM_CIPHERTEXT || l != KEM_SHARED || p != KEM_PUBLIC || !begin()) return BC_FAILED;
    if (!mlkem_available()) return finish(0, ss, KEM_SHARED);
    size_t cn = KEM_CIPHERTEXT, sn = KEM_SHARED;
    EVP_PKEY *key = EVP_PKEY_new_raw_public_key_ex(NULL, mlkem, NULL, pk, KEM_PUBLIC);
    if (key == NULL) {
        finish(0, ss, KEM_SHARED);
        return BC_INVALID_KEY;
    }
    EVP_PKEY_CTX *ctx = EVP_PKEY_CTX_new_from_pkey(NULL, key, NULL);
    int ok = ctx != NULL
        && EVP_PKEY_encapsulate_init(ctx, NULL) == 1
        && EVP_PKEY_encapsulate(ctx, ct, &cn, ss, &sn) == 1
        && cn == KEM_CIPHERTEXT && sn == KEM_SHARED;
    EVP_PKEY_CTX_free(ctx);
    EVP_PKEY_free(key);
    return finish(ok, ss, KEM_SHARED);
}

/* Loading a secret key checks its ranges, its public key hash and, with the
 * default provider settings, that its two halves belong together. A ciphertext
 * that does not match still succeeds, with the implicit-rejection secret. */
int bc_ossl_mlkem768_decap(uint8_t *ss, size_t l, const uint8_t *ct, size_t c,
                           const uint8_t *sk, size_t s) {
    if (l != KEM_SHARED || c != KEM_CIPHERTEXT || s != KEM_SECRET || !begin()) return BC_FAILED;
    if (!mlkem_available()) return finish(0, ss, KEM_SHARED);
    size_t sn = KEM_SHARED;
    EVP_PKEY *key = EVP_PKEY_new_raw_private_key_ex(NULL, mlkem, NULL, sk, KEM_SECRET);
    if (key == NULL) {
        finish(0, ss, KEM_SHARED);
        return BC_INVALID_KEY;
    }
    EVP_PKEY_CTX *ctx = EVP_PKEY_CTX_new_from_pkey(NULL, key, NULL);
    int ok = ctx != NULL
        && EVP_PKEY_decapsulate_init(ctx, NULL) == 1
        && EVP_PKEY_decapsulate(ctx, ss, &sn, ct, KEM_CIPHERTEXT) == 1 && sn == KEM_SHARED
        && no_errors();
    EVP_PKEY_CTX_free(ctx);
    EVP_PKEY_free(key);
    return finish(ok, ss, KEM_SHARED);
}

/* ChaCha20-Poly1305, RFC 8439: ciphertext || tag */

/* EVP takes int lengths, so feed long inputs in parts. */
static int feed(EVP_CIPHER_CTX *ctx, uint8_t *out, const uint8_t *in, size_t len) {
    while (len != 0) {
        int part = len > (1 << 20) ? 1 << 20 : (int)len, n = 0;
        if (EVP_CipherUpdate(ctx, out, &n, in, part) != 1 || n != part) return 0;
        if (out != NULL) out += part;
        in += part;
        len -= (size_t)part;
    }
    return 1;
}

static EVP_CIPHER_CTX *aead_start(const uint8_t *key, const uint8_t *nonce,
                                  const uint8_t *aad, size_t a, int seal) {
    EVP_CIPHER *cipher = EVP_CIPHER_fetch(NULL, "ChaCha20-Poly1305", NULL);
    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    int ok = cipher != NULL && ctx != NULL
        && EVP_CIPHER_get_key_length(cipher) == KEY && EVP_CIPHER_get_iv_length(cipher) == NONCE
        && EVP_CipherInit_ex2(ctx, cipher, key, nonce, seal, NULL) == 1
        && feed(ctx, NULL, aad, a);
    EVP_CIPHER_free(cipher);
    if (ok) return ctx;
    EVP_CIPHER_CTX_free(ctx);
    return NULL;
}

int bc_ossl_chacha20_poly1305_seal(uint8_t *out, size_t o, const uint8_t *key, size_t k,
                                   const uint8_t *nonce, size_t nl, const uint8_t *aad, size_t a,
                                   const uint8_t *data, size_t d) {
    if (k != KEY || nl != NONCE || o < TAG || o - TAG != d || !begin()) return BC_FAILED;
    int n = 0;
    EVP_CIPHER_CTX *ctx = aead_start(key, nonce, aad, a, 1);
    int ok = ctx != NULL && feed(ctx, out, data, d)
        && EVP_CipherFinal_ex(ctx, out + d, &n) == 1 && n == 0
        && EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_AEAD_GET_TAG, TAG, out + d) == 1;
    EVP_CIPHER_CTX_free(ctx);
    return finish(ok, out, o);
}

/* The plaintext is written before the tag is checked, and cleared if it fails. */
int bc_ossl_chacha20_poly1305_open(uint8_t *out, size_t o, const uint8_t *key, size_t k,
                                   const uint8_t *nonce, size_t nl, const uint8_t *aad, size_t a,
                                   const uint8_t *sealed, size_t s) {
    if (k != KEY || nl != NONCE || s < TAG || s - TAG != o || !begin()) return BC_FAILED;
    int n = 0;
    uint8_t tag[TAG], rest[TAG];
    memcpy(tag, sealed + o, TAG);
    EVP_CIPHER_CTX *ctx = aead_start(key, nonce, aad, a, 0);
    int ok = ctx != NULL && feed(ctx, out, sealed, o)
        && EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_AEAD_SET_TAG, TAG, tag) == 1
        && EVP_CipherFinal_ex(ctx, rest, &n) == 1 && n == 0;
    EVP_CIPHER_CTX_free(ctx);
    return finish(ok, out, o);
}

/* BLAKE2, HMAC and Argon2id */

static int blake2(const char *name, uint8_t *out, size_t o, const uint8_t *data, size_t d) {
    if (o != HASH || !begin()) return BC_FAILED;
    size_t size = HASH;
    unsigned int n = 0;
    uint8_t digest[EVP_MAX_MD_SIZE];
    OSSL_PARAM params[] = {
        OSSL_PARAM_construct_size_t(OSSL_DIGEST_PARAM_SIZE, &size),
        OSSL_PARAM_construct_end(),
    };
    EVP_MD *md = EVP_MD_fetch(NULL, name, NULL);
    EVP_MD_CTX *ctx = EVP_MD_CTX_new();
    int ok = md != NULL && ctx != NULL
        && EVP_DigestInit_ex2(ctx, md, params) == 1
        && EVP_DigestUpdate(ctx, bytes(data, d), d) == 1
        && EVP_DigestFinal_ex(ctx, digest, &n) == 1 && n == HASH;
    if (ok) memcpy(out, digest, HASH);
    OPENSSL_cleanse(digest, sizeof digest);
    EVP_MD_CTX_free(ctx);
    EVP_MD_free(md);
    return finish(ok, out, HASH);
}

int bc_ossl_blake2s_256(uint8_t *out, size_t o, const uint8_t *data, size_t d) {
    return blake2("BLAKE2S-256", out, o, data, d);
}

/* BLAKE2b with a 32-byte output, not a truncated BLAKE2b-512. */
int bc_ossl_blake2b_256(uint8_t *out, size_t o, const uint8_t *data, size_t d) {
    return blake2("BLAKE2B-512", out, o, data, d);
}

int bc_ossl_hmac_blake2s(uint8_t *out, size_t o, const uint8_t *key, size_t k,
                         const uint8_t *data, size_t d, const uint8_t *tail, size_t t) {
    if (o != HASH || !begin()) return BC_FAILED;
    size_t n = 0;
    char digest[] = "BLAKE2S-256";
    OSSL_PARAM params[] = {
        OSSL_PARAM_construct_utf8_string(OSSL_MAC_PARAM_DIGEST, digest, 0),
        OSSL_PARAM_construct_end(),
    };
    EVP_MAC *mac = EVP_MAC_fetch(NULL, "HMAC", NULL);
    EVP_MAC_CTX *ctx = mac != NULL ? EVP_MAC_CTX_new(mac) : NULL;
    int ok = ctx != NULL
        && EVP_MAC_init(ctx, bytes(key, k), k, params) == 1
        && EVP_MAC_update(ctx, bytes(data, d), d) == 1
        && EVP_MAC_update(ctx, bytes(tail, t), t) == 1
        && EVP_MAC_final(ctx, out, &n, HASH) == 1 && n == HASH;
    EVP_MAC_CTX_free(ctx);
    EVP_MAC_free(mac);
    return finish(ok, out, HASH);
}

/* Lanes are computed on the calling thread. The caller checks the parameters
 * first to report which one is wrong; OpenSSL checks them again. */
int bc_ossl_argon2id(uint8_t *out, size_t o, const uint8_t *password, size_t p,
                     const uint8_t *salt, size_t s, uint32_t mem_kib, uint32_t iterations,
                     uint32_t lanes) {
    if (o != KEY || !begin()) return BC_FAILED;
    OSSL_PARAM params[] = {
        OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_PASSWORD, (void *)bytes(password, p), p),
        OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_SALT, (void *)bytes(salt, s), s),
        OSSL_PARAM_construct_uint32(OSSL_KDF_PARAM_ARGON2_MEMCOST, &mem_kib),
        OSSL_PARAM_construct_uint32(OSSL_KDF_PARAM_ITER, &iterations),
        OSSL_PARAM_construct_uint32(OSSL_KDF_PARAM_ARGON2_LANES, &lanes),
        OSSL_PARAM_construct_end(),
    };
    EVP_KDF *kdf = EVP_KDF_fetch(NULL, "ARGON2ID", NULL);
    EVP_KDF_CTX *ctx = kdf != NULL ? EVP_KDF_CTX_new(kdf) : NULL;
    int ok = ctx != NULL && EVP_KDF_derive(ctx, out, KEY, params) == 1 && no_errors();
    EVP_KDF_CTX_free(ctx);
    EVP_KDF_free(kdf);
    return finish(ok, out, KEY);
}
