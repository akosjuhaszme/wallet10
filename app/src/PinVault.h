// SPDX-License-Identifier: MIT
// PinVault: PIN-protected encryption of app secrets, shared by the Berry apps
// (AuthBerry accounts, Wallet10 ID documents). Plain C++ (no Qt, no exceptions); needs only a
// bundled Mbed TLS 3.6 with MBEDTLS_PKCS5_C, GCM_C, AES_C, ENTROPY_C, CTR_DRBG_C (all on in the
// default config). Copy PinVault.h/.cpp as they are.
//
// Envelope design:
// - A random 256-bit DATA KEY encrypts the app's data (any binary blob, e.g. 1 MB photos).
// - The PIN only wraps the data key: KEK = PBKDF2-HMAC-SHA256(PIN, salt, iterations, 32 bytes).
//   Changing the PIN re-wraps the data key; the data files stay as they are.
// - Cipher everywhere: AES-256-GCM, fresh random 96-bit nonce per seal, header bytes as AAD.
//
// Key file ("wrapped key", ~92 bytes, integers big-endian):
//   "PVK1" | u32 iterations | salt[16] | nonce[12] | AES-GCM(KEK, data key)[32] | tag[16]
// Data blob:
//   "PVD1" | nonce[12] | AES-GCM(data key, plaintext) | tag[16]
//
// A wrong PIN shows up as a failed tag on the key file (WrongPin). Iterations are stored in the
// key file, so each app may calibrate them (calibrateIterations) when the PIN is set.
//
// Honest limit: anyone who copies the key file (root, backup) can guess a short PIN offline;
// iterations only make each guess slower. Suggest 6+ characters.
#ifndef PINVAULT_H
#define PINVAULT_H

#include <stddef.h>
#include <string>

namespace pinvault {

enum Result { Ok = 0, WrongPin = 1, Corrupt = 2, Failed = 3 };

const size_t SaltSize = 16;
const size_t NonceSize = 12;
const size_t TagSize = 16;
const size_t KeySize = 32;
const size_t KeyFileSize = 4 + 4 + SaltSize + NonceSize + KeySize + TagSize;
const size_t DataOverhead = 4 + NonceSize + TagSize;

// The unwrapped data key. Keep it in memory only while the app is unlocked; wipe() on lock.
struct DataKey {
    unsigned char bytes[KeySize];
    bool valid;
    DataKey();
    ~DataKey();
    void wipe();
};

bool randomBytes(unsigned char *out, size_t len);

// New vault: random data key, wrapped with the PIN. Write *keyFile to disk.
Result create(const std::string &pin, unsigned iterations, DataKey *key, std::string *keyFile);
// Unwrap the data key with the PIN.
Result unlock(const std::string &keyFile, const std::string &pin, DataKey *key);
// Change the PIN: wrap the same data key again (new salt). Data blobs stay valid.
Result rewrap(const DataKey &key, const std::string &newPin, unsigned iterations, std::string *keyFile);
// Iterations stored in a key file (0 if not a key file).
unsigned iterationsOf(const std::string &keyFile);

// Encrypt / decrypt any binary data with the data key. open() leaves *plain untouched on error.
Result seal(const DataKey &key, const std::string &plain, std::string *blob);
Result open(const DataKey &key, const std::string &blob, std::string *plain);
// Same with raw buffers (out must hold len + DataOverhead / len - DataOverhead bytes).
Result sealBuf(const DataKey &key, const unsigned char *in, size_t len, unsigned char *out);
Result openBuf(const DataKey &key, const unsigned char *in, size_t len, unsigned char *out);

// Iterations that take about targetMs here (measured, clamped to [minIter, maxIter]).
unsigned calibrateIterations(unsigned targetMs, unsigned minIter, unsigned maxIter);

// Overwrite a string's bytes, then clear it.
void wipe(std::string *s);

} // namespace pinvault

#endif
