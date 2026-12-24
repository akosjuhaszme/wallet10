// SPDX-License-Identifier: MIT
#include "PinVault.h"

#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/gcm.h>
#include <mbedtls/md.h>
#include <mbedtls/pkcs5.h>
#include <mbedtls/platform_util.h>
#include <string.h>
#include <time.h>

namespace pinvault {

static const char KeyMagic[4] = { 'P', 'V', 'K', '1' };
static const char DataMagic[4] = { 'P', 'V', 'D', '1' };
static const unsigned MaxIterations = 20000000;
static const size_t KeyHeader = 4 + 4 + SaltSize + NonceSize;

DataKey::DataKey() : valid(false) { memset(bytes, 0, sizeof bytes); }
DataKey::~DataKey() { wipe(); }
void DataKey::wipe()
{
    mbedtls_platform_zeroize(bytes, sizeof bytes);
    valid = false;
}

void wipe(std::string *s)
{
    if (!s)
        return;
    if (!s->empty())
        mbedtls_platform_zeroize(&(*s)[0], s->size());
    s->clear();
}

bool randomBytes(unsigned char *out, size_t len)
{
    mbedtls_entropy_context entropy;
    mbedtls_ctr_drbg_context drbg;
    mbedtls_entropy_init(&entropy);
    mbedtls_ctr_drbg_init(&drbg);
    static const char pers[] = "pinvault";
    bool ok = mbedtls_ctr_drbg_seed(&drbg, mbedtls_entropy_func, &entropy,
                                    reinterpret_cast<const unsigned char *>(pers), sizeof pers - 1) == 0
              && mbedtls_ctr_drbg_random(&drbg, out, len) == 0;
    mbedtls_ctr_drbg_free(&drbg);
    mbedtls_entropy_free(&entropy);
    return ok;
}

static bool derive(const std::string &pin, const unsigned char *salt, unsigned iterations, unsigned char *kek)
{
    return mbedtls_pkcs5_pbkdf2_hmac_ext(MBEDTLS_MD_SHA256,
                                         reinterpret_cast<const unsigned char *>(pin.data()), pin.size(),
                                         salt, SaltSize, iterations, KeySize, kek) == 0;
}

static void putU32(unsigned char *p, unsigned v)
{
    p[0] = (unsigned char)(v >> 24);
    p[1] = (unsigned char)(v >> 16);
    p[2] = (unsigned char)(v >> 8);
    p[3] = (unsigned char)v;
}

static unsigned getU32(const unsigned char *p)
{
    return (unsigned(p[0]) << 24) | (unsigned(p[1]) << 16) | (unsigned(p[2]) << 8) | unsigned(p[3]);
}

// AES-256-GCM; header = AAD, nonce inside header at nonceOff.
static int gcmEncrypt(const unsigned char *key, const unsigned char *aad, size_t aadLen, const unsigned char *nonce,
                      const unsigned char *in, size_t len, unsigned char *out, unsigned char *tag)
{
    mbedtls_gcm_context gcm;
    mbedtls_gcm_init(&gcm);
    int rc = mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, key, KeySize * 8);
    if (rc == 0)
        rc = mbedtls_gcm_crypt_and_tag(&gcm, MBEDTLS_GCM_ENCRYPT, len, nonce, NonceSize, aad, aadLen, in, out,
                                       TagSize, tag);
    mbedtls_gcm_free(&gcm);
    return rc;
}

static int gcmDecrypt(const unsigned char *key, const unsigned char *aad, size_t aadLen, const unsigned char *nonce,
                      const unsigned char *in, size_t len, const unsigned char *tag, unsigned char *out)
{
    mbedtls_gcm_context gcm;
    mbedtls_gcm_init(&gcm);
    int rc = mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, key, KeySize * 8);
    if (rc == 0)
        rc = mbedtls_gcm_auth_decrypt(&gcm, len, nonce, NonceSize, aad, aadLen, tag, TagSize, in, out);
    mbedtls_gcm_free(&gcm);
    return rc;
}

static Result wrap(const DataKey &key, const std::string &pin, unsigned iterations, std::string *keyFile)
{
    if (!key.valid || !keyFile || pin.empty() || iterations == 0 || iterations > MaxIterations)
        return Failed;
    unsigned char f[KeyFileSize];
    memcpy(f, KeyMagic, 4);
    putU32(f + 4, iterations);
    if (!randomBytes(f + 8, SaltSize + NonceSize))
        return Failed;
    unsigned char kek[KeySize];
    Result r = Failed;
    if (derive(pin, f + 8, iterations, kek)
        && gcmEncrypt(kek, f, KeyHeader, f + 8 + SaltSize, key.bytes, KeySize, f + KeyHeader,
                      f + KeyHeader + KeySize) == 0) {
        keyFile->assign(reinterpret_cast<const char *>(f), KeyFileSize);
        r = Ok;
    }
    mbedtls_platform_zeroize(kek, sizeof kek);
    return r;
}

Result create(const std::string &pin, unsigned iterations, DataKey *key, std::string *keyFile)
{
    if (!key)
        return Failed;
    key->wipe();
    if (!randomBytes(key->bytes, KeySize))
        return Failed;
    key->valid = true;
    Result r = wrap(*key, pin, iterations, keyFile);
    if (r != Ok)
        key->wipe();
    return r;
}

Result rewrap(const DataKey &key, const std::string &newPin, unsigned iterations, std::string *keyFile)
{
    return wrap(key, newPin, iterations, keyFile);
}

unsigned iterationsOf(const std::string &keyFile)
{
    if (keyFile.size() != KeyFileSize || memcmp(keyFile.data(), KeyMagic, 4) != 0)
        return 0;
    return getU32(reinterpret_cast<const unsigned char *>(keyFile.data()) + 4);
}

Result unlock(const std::string &keyFile, const std::string &pin, DataKey *key)
{
    if (!key)
        return Failed;
    const unsigned iterations = iterationsOf(keyFile);
    if (iterations == 0 || iterations > MaxIterations)
        return Corrupt;
    const unsigned char *f = reinterpret_cast<const unsigned char *>(keyFile.data());
    unsigned char kek[KeySize], dk[KeySize];
    Result r = Failed;
    if (derive(pin, f + 8, iterations, kek)) {
        int rc = gcmDecrypt(kek, f, KeyHeader, f + 8 + SaltSize, f + KeyHeader, KeySize, f + KeyHeader + KeySize, dk);
        if (rc == 0) {
            memcpy(key->bytes, dk, KeySize);
            key->valid = true;
            r = Ok;
        } else {
            r = rc == MBEDTLS_ERR_GCM_AUTH_FAILED ? WrongPin : Failed;
        }
    }
    mbedtls_platform_zeroize(kek, sizeof kek);
    mbedtls_platform_zeroize(dk, sizeof dk);
    return r;
}

Result sealBuf(const DataKey &key, const unsigned char *in, size_t len, unsigned char *out)
{
    if (!key.valid || !out || (len && !in))
        return Failed;
    memcpy(out, DataMagic, 4);
    if (!randomBytes(out + 4, NonceSize))
        return Failed;
    const size_t h = 4 + NonceSize;
    return gcmEncrypt(key.bytes, out, h, out + 4, in, len, out + h, out + h + len) == 0 ? Ok : Failed;
}

Result openBuf(const DataKey &key, const unsigned char *in, size_t len, unsigned char *out)
{
    if (!key.valid || !in)
        return Failed;
    if (len < DataOverhead || memcmp(in, DataMagic, 4) != 0)
        return Corrupt;
    const size_t h = 4 + NonceSize, n = len - DataOverhead;
    int rc = gcmDecrypt(key.bytes, in, h, in + 4, in + h, n, in + h + n, out);
    if (rc == 0)
        return Ok;
    if (n && out)
        mbedtls_platform_zeroize(out, n);
    return rc == MBEDTLS_ERR_GCM_AUTH_FAILED ? Corrupt : Failed;
}

Result seal(const DataKey &key, const std::string &plain, std::string *blob)
{
    if (!blob)
        return Failed;
    std::string out(plain.size() + DataOverhead, '\0');
    Result r = sealBuf(key, reinterpret_cast<const unsigned char *>(plain.data()), plain.size(),
                       reinterpret_cast<unsigned char *>(&out[0]));
    if (r == Ok)
        blob->swap(out);
    return r;
}

Result open(const DataKey &key, const std::string &blob, std::string *plain)
{
    if (!plain)
        return Failed;
    if (blob.size() < DataOverhead)
        return Corrupt;
    std::string out(blob.size() - DataOverhead, '\0');
    unsigned char scratch;
    Result r = openBuf(key, reinterpret_cast<const unsigned char *>(blob.data()), blob.size(),
                       out.empty() ? &scratch : reinterpret_cast<unsigned char *>(&out[0]));
    if (r != Ok) {
        wipe(&out);
        return r;
    }
    wipe(plain);
    plain->swap(out);
    return Ok;
}

static double msSince(const struct timespec &a)
{
    struct timespec b;
    clock_gettime(CLOCK_MONOTONIC, &b);
    return (b.tv_sec - a.tv_sec) * 1000.0 + (b.tv_nsec - a.tv_nsec) / 1e6;
}

unsigned calibrateIterations(unsigned targetMs, unsigned minIter, unsigned maxIter)
{
    unsigned char salt[SaltSize] = { 0 }, kek[KeySize];
    unsigned n = 5000;
    double ms = 0;
    for (;;) {
        struct timespec t0;
        clock_gettime(CLOCK_MONOTONIC, &t0);
        derive("calibrate", salt, n, kek);
        ms = msSince(t0);
        if (ms >= 100 || n >= maxIter)
            break;
        n *= 4;
    }
    mbedtls_platform_zeroize(kek, sizeof kek);
    double want = ms > 0 ? n * (targetMs / ms) : maxIter;
    if (want < minIter)
        want = minIter;
    if (want > maxIter)
        want = maxIter;
    return unsigned(want);
}

} // namespace pinvault
