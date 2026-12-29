// SPDX-License-Identifier: MIT
#include "DocumentBackup.h"
#include "DocumentStore.h"

#include <mbedtls/sha256.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

using wallet::Document;

namespace documentbackup {
namespace {

const char Magic[] = "W10B";
const unsigned Version = 1;
const size_t HashSize = 32;
const size_t HeaderSize = 8 + pinvault::KeyFileSize;
// The app writes at most 2,000,000 rounds; a file asking for far more would only hang the phone.
const unsigned MaxIterations = 10000000;

std::string u32(size_t value)
{
    std::string s(4, '\0');
    for (int i = 0; i < 4; ++i)
        s[size_t(i)] = static_cast<char>((value >> (24 - 8 * i)) & 0xFF);
    return s;
}

unsigned readU32(const char *p)
{
    const unsigned char *b = reinterpret_cast<const unsigned char *>(p);
    return (unsigned(b[0]) << 24) | (unsigned(b[1]) << 16) | (unsigned(b[2]) << 8) | unsigned(b[3]);
}

class Hash
{
public:
    Hash() { mbedtls_sha256_init(&m_context); m_ok = mbedtls_sha256_starts(&m_context, 0) == 0; }
    ~Hash() { mbedtls_sha256_free(&m_context); }
    void add(const char *data, size_t size)
    {
        m_ok = m_ok && mbedtls_sha256_update(&m_context, reinterpret_cast<const unsigned char *>(data), size) == 0;
    }
    bool finish(std::string *out)
    {
        unsigned char sum[HashSize];
        if (!m_ok || mbedtls_sha256_finish(&m_context, sum) != 0)
            return false;
        out->assign(reinterpret_cast<const char *>(sum), HashSize);
        return true;
    }
private:
    Hash(const Hash &);
    Hash &operator=(const Hash &);
    mbedtls_sha256_context m_context;
    bool m_ok;
};

// Closes the file when it goes out of scope.
struct File
{
    FILE *f;
    File(const std::string &path, const char *mode) : f(fopen(path.c_str(), mode)) {}
    ~File() { close(); }
    bool close()
    {
        const bool ok = f && fclose(f) == 0;
        f = 0;
        return ok;
    }
private:
    File(const File &);
    File &operator=(const File &);
};

bool put(FILE *f, Hash *hash, const std::string &data)
{
    hash->add(data.data(), data.size());
    return fwrite(data.data(), 1, data.size(), f) == data.size();
}

bool putBlock(FILE *f, Hash *hash, const pinvault::DataKey &key, const std::string &plain)
{
    std::string blob;
    return pinvault::seal(key, plain, &blob) == pinvault::Ok && put(f, hash, u32(blob.size())) && put(f, hash, blob);
}

bool get(FILE *f, size_t size, std::string *out)
{
    std::string data(size, '\0');
    if (size != 0 && fread(&data[0], 1, size, f) != size)
        return false;
    out->swap(data);
    return true;
}

// *left = bytes before the checksum that have not been read yet.
bool getBlock(FILE *f, const pinvault::DataKey &key, size_t *left, std::string *plain)
{
    std::string size, blob;
    if (*left < 4 || !get(f, 4, &size))
        return false;
    *left -= 4;
    const size_t n = readU32(size.data());
    if (n > *left || !get(f, n, &blob))
        return false;
    *left -= n;
    return pinvault::open(key, blob, plain) == pinvault::Ok;
}

Result writeTo(const std::string &path, const std::string &password, unsigned iterations,
               const std::vector<Document> &documents, const std::string &storeDirectory,
               const pinvault::DataKey &storeKey)
{
    pinvault::DataKey key;
    std::string keyFile;
    if (pinvault::create(password, iterations, &key, &keyFile) != pinvault::Ok)
        return Failed;
    File out(path, "wb");
    if (!out.f)
        return Failed;
    Hash hash;
    std::string plain = wallet::writeDocuments(documents);
    bool ok = put(out.f, &hash, std::string(Magic, 4) + u32(Version) + keyFile) && putBlock(out.f, &hash, key, plain);
    pinvault::wipe(&plain);
    for (size_t i = 0; i < documents.size() && ok; ++i) {
        const std::string *const names[2] = { &documents[i].frontFile, &documents[i].backFile };
        for (int side = 0; side < 2 && ok; ++side) {
            if (names[side]->empty())
                continue;
            std::string jpeg;
            if (!DocumentStore::readPhotoFile(storeDirectory, storeKey, *names[side], &jpeg))
                return PhotoMissing;
            plain.reserve(names[side]->size() + jpeg.size());
            plain.assign(*names[side]).append(jpeg);
            pinvault::wipe(&jpeg);
            ok = putBlock(out.f, &hash, key, plain);
            pinvault::wipe(&plain);
        }
    }
    std::string sum;
    ok = ok && hash.finish(&sum) && fwrite(sum.data(), 1, sum.size(), out.f) == sum.size()
         && fflush(out.f) == 0 && fsync(fileno(out.f)) == 0;
    return out.close() && ok ? Ok : Failed;
}

// Checks the checksum and leaves the file at its start.
Result verify(FILE *f, size_t *size)
{
    if (fseek(f, 0, SEEK_END) != 0)
        return Failed;
    const long end = ftell(f);
    if (end < 0)
        return Failed;
    rewind(f);
    std::string head;
    if (size_t(end) < HeaderSize + HashSize || !get(f, HeaderSize, &head) || head.compare(0, 4, Magic, 4) != 0
        || readU32(head.data() + 4) != Version)
        return NotABackup;
    Hash hash;
    hash.add(head.data(), head.size());
    size_t left = size_t(end) - HeaderSize - HashSize;
    char buffer[16384];
    while (left > 0) {
        const size_t n = fread(buffer, 1, left < sizeof buffer ? left : sizeof buffer, f);
        if (n == 0)
            return Failed;
        hash.add(buffer, n);
        left -= n;
    }
    std::string stored, sum;
    if (!get(f, HashSize, &stored) || !hash.finish(&sum))
        return Failed;
    if (stored != sum)
        return Damaged;
    rewind(f);
    *size = size_t(end);
    return Ok;
}

} // namespace

Result write(const std::string &target, const std::string &password, unsigned iterations,
             const std::vector<Document> &documents, const std::string &storeDirectory,
             const pinvault::DataKey &storeKey)
{
    const std::string side = target + ".part";
    Result r = writeTo(side, password, iterations, documents, storeDirectory, storeKey);
    if (r == Ok && ::rename(side.c_str(), target.c_str()) != 0)
        r = Failed;
    if (r != Ok)
        ::unlink(side.c_str());
    return r;
}

Result read(const std::string &source, const std::string &password, const std::vector<std::string> &present,
            const std::string &storeDirectory, const pinvault::DataKey &storeKey,
            std::vector<Document> *added, size_t *already)
{
    added->clear();
    *already = 0;
    File in(source, "rb");
    if (!in.f)
        return Failed;
    size_t size = 0;
    const Result checked = verify(in.f, &size);
    if (checked != Ok)
        return checked;

    std::string head;
    if (!get(in.f, HeaderSize, &head))
        return Failed;
    const std::string keyFile = head.substr(8);
    if (pinvault::iterationsOf(keyFile) > MaxIterations)
        return Damaged;
    pinvault::DataKey key;
    const pinvault::Result unlocked = pinvault::unlock(keyFile, password, &key);
    if (unlocked != pinvault::Ok)
        return unlocked == pinvault::WrongPin ? WrongPassword : (unlocked == pinvault::Corrupt ? Damaged : Failed);

    size_t left = size - HeaderSize - HashSize;
    std::string plain;
    std::vector<Document> documents;
    const bool listed = getBlock(in.f, key, &left, &plain) && wallet::readDocuments(plain, &documents);
    pinvault::wipe(&plain);
    if (!listed)
        return Damaged;

    std::vector<std::string> known(present);
    std::vector<Document> fresh;
    std::vector<std::string> written; // photo files to delete again when something fails
    Result r = Ok;
    for (size_t i = 0; i < documents.size() && r == Ok; ++i) {
        Document &d = documents[i];
        bool have = d.id.empty();
        for (size_t k = 0; k < known.size() && !have; ++k)
            have = known[k] == d.id;
        std::string *const names[2] = { &d.frontFile, &d.backFile };
        for (int side = 0; side < 2 && r == Ok; ++side) {
            if (names[side]->empty())
                continue;
            const size_t n = names[side]->size();
            if (!getBlock(in.f, key, &left, &plain) || plain.size() <= n || plain.compare(0, n, *names[side]) != 0) {
                r = Damaged;
            } else if (!have) {
                plain.erase(0, n);
                if (DocumentStore::writePhotoFile(storeDirectory, storeKey, plain, names[side]))
                    written.push_back(*names[side]);
                else
                    r = Failed;
            }
            pinvault::wipe(&plain);
        }
        if (have) {
            ++*already;
        } else {
            known.push_back(d.id);
            fresh.push_back(d);
        }
    }
    if (r != Ok) {
        for (size_t i = 0; i < written.size(); ++i)
            DocumentStore::deletePhotoFile(storeDirectory, written[i]);
        return r;
    }
    added->swap(fresh);
    return Ok;
}

} // namespace documentbackup
