// SPDX-License-Identifier: MIT
#include "DocumentStore.h"

#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

using wallet::Document;

namespace {

const size_t NameSize = 32;
const long UndoSeconds = 24 * 60 * 60;

bool randomName(std::string *name)
{
    unsigned char bytes[NameSize / 2];
    if (!pinvault::randomBytes(bytes, sizeof bytes))
        return false;
    static const char hex[] = "0123456789abcdef";
    name->clear();
    for (size_t i = 0; i < sizeof bytes; ++i) {
        name->push_back(hex[bytes[i] >> 4]);
        name->push_back(hex[bytes[i] & 15]);
    }
    return true;
}

bool readFile(const std::string &path, std::string *out)
{
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return false;
    std::string data;
    char buffer[16384];
    size_t n;
    while ((n = fread(buffer, 1, sizeof buffer, f)) > 0)
        data.append(buffer, n);
    const bool ok = ferror(f) == 0;
    fclose(f);
    if (ok)
        out->swap(data);
    return ok;
}

// Write to a side file, flush to storage, then rename over the old one.
bool writeFile(const std::string &path, const std::string &data)
{
    const std::string side = path + ".new";
    const int fd = ::open(side.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0)
        return false;
    size_t done = 0;
    while (done < data.size()) {
        const ssize_t n = ::write(fd, data.data() + done, data.size() - done);
        if (n <= 0)
            break;
        done += static_cast<size_t>(n);
    }
    const bool synced = done == data.size() && fsync(fd) == 0;
    const bool closed = ::close(fd) == 0;
    if (synced && closed && ::rename(side.c_str(), path.c_str()) == 0)
        return true;
    ::unlink(side.c_str());
    return false;
}

void wipeDocuments(std::vector<Document> *documents)
{
    for (size_t i = 0; i < documents->size(); ++i) {
        Document &d = (*documents)[i];
        pinvault::wipe(&d.title);
        pinvault::wipe(&d.number);
        pinvault::wipe(&d.holder);
        pinvault::wipe(&d.issuer);
        pinvault::wipe(&d.expiry);
        pinvault::wipe(&d.notes);
    }
    documents->clear();
}

bool endsWith(const std::string &s, const std::string &tail)
{
    return s.size() >= tail.size() && s.compare(s.size() - tail.size(), tail.size(), tail) == 0;
}

} // namespace

DocumentStore::DocumentStore(const std::string &directory) : m_directory(directory)
{
    ::mkdir(m_directory.c_str(), 0700);
}

bool DocumentStore::hasVault() const
{
    struct stat st;
    return ::stat(path("vault.key").c_str(), &st) == 0;
}

bool DocumentStore::readKeyFile(std::string *keyFile) const
{
    return readFile(path("vault.key"), keyFile);
}

bool DocumentStore::initialise(const pinvault::DataKey &key, const std::string &keyFile)
{
    if (hasVault() || !key.valid)
        return false;
    m_key = key;
    std::vector<Document> none;
    if (commit(&none) && writeFile(path("vault.key"), keyFile))
        return true;
    lock();
    return false;
}

bool DocumentStore::replaceKeyFile(const std::string &keyFile)
{
    return hasVault() && pinvault::iterationsOf(keyFile) != 0 && writeFile(path("vault.key"), keyFile);
}

bool DocumentStore::open(const pinvault::DataKey &key)
{
    lock();
    std::string blob, plain;
    std::vector<Document> documents;
    if (!readFile(path("index.bin"), &blob) || pinvault::open(key, blob, &plain) != pinvault::Ok)
        return false;
    const bool ok = wallet::readDocuments(plain, &documents);
    pinvault::wipe(&plain);
    if (!ok)
        return false;
    m_key = key;
    m_documents.swap(documents);
    loadRemoved();
    removeOrphans();
    return true;
}

void DocumentStore::lock()
{
    m_key.wipe();
    wipeDocuments(&m_documents);
    wipeDocuments(&m_removed);
}

bool DocumentStore::destroy()
{
    lock();
    // The key goes first: without it the rest is unreadable even if a delete fails.
    ::unlink(path("vault.key").c_str());
    ::unlink(path("index.bin").c_str());
    ::unlink(path("removed.bin").c_str());
    removeOrphans();
    return !hasVault();
}

int DocumentStore::indexOf(const std::string &id) const
{
    for (size_t i = 0; i < m_documents.size(); ++i)
        if (m_documents[i].id == id)
            return static_cast<int>(i);
    return -1;
}

bool DocumentStore::find(const std::string &id, Document *out) const
{
    const int i = indexOf(id);
    if (i < 0)
        return false;
    *out = m_documents[static_cast<size_t>(i)];
    return true;
}

bool DocumentStore::commit(std::vector<Document> *next)
{
    if (!m_key.valid)
        return false;
    std::string plain = wallet::writeDocuments(*next);
    std::string blob;
    const bool sealed = pinvault::seal(m_key, plain, &blob) == pinvault::Ok;
    pinvault::wipe(&plain);
    if (!sealed || !writeFile(path("index.bin"), blob))
        return false;
    m_documents.swap(*next);
    return true;
}

bool DocumentStore::put(Document *document)
{
    std::vector<Document> next = m_documents;
    if (document->id.empty()) {
        Document added = *document;
        if (!randomName(&added.id))
            return false;
        added.frontFile.clear();
        added.backFile.clear();
        next.push_back(added);
        if (!commit(&next))
            return false;
        *document = added;
        return true;
    }
    const int i = indexOf(document->id);
    if (i < 0)
        return false;
    Document &stored = next[static_cast<size_t>(i)];
    document->frontFile = stored.frontFile;
    document->backFile = stored.backFile;
    stored = *document;
    return commit(&next);
}

bool DocumentStore::remove(const std::string &id)
{
    const int i = indexOf(id);
    if (i < 0)
        return false;
    // The undo copy first: if the app dies in between, loadRemoved() sees that the document is
    // still in the list and drops the copy.
    std::vector<Document> removed(1, m_documents[static_cast<size_t>(i)]);
    std::vector<Document> next = m_documents;
    next.erase(next.begin() + i);
    if (!writeRemoved(removed))
        return false;
    if (!commit(&next)) {
        if (m_removed.empty() || !writeRemoved(m_removed))
            ::unlink(path("removed.bin").c_str());
        return false;
    }
    for (size_t r = 0; r < m_removed.size(); ++r)
        unlinkPhotos(m_removed[r]);
    wipeDocuments(&m_removed);
    m_removed.swap(removed);
    return true;
}

bool DocumentStore::restoreRemoved()
{
    if (m_removed.empty())
        return false;
    std::vector<Document> next = m_documents;
    next.push_back(m_removed[0]);
    if (!commit(&next))
        return false;
    ::unlink(path("removed.bin").c_str());
    wipeDocuments(&m_removed); // the photo files belong to the list again
    return true;
}

bool DocumentStore::writeRemoved(const std::vector<Document> &removed) const
{
    std::string plain = wallet::writeDocuments(removed);
    std::string blob;
    const bool sealed = pinvault::seal(m_key, plain, &blob) == pinvault::Ok;
    pinvault::wipe(&plain);
    return sealed && writeFile(path("removed.bin"), blob);
}

// Reads the undo copy, or deletes it when it is too old, damaged or back in the list.
// Its photos are then orphans, which open() removes.
void DocumentStore::loadRemoved()
{
    const std::string file = path("removed.bin");
    struct stat st;
    if (::stat(file.c_str(), &st) != 0)
        return;
    std::string blob, plain;
    std::vector<Document> removed;
    if (::time(0) - st.st_mtime <= UndoSeconds && readFile(file, &blob)
        && pinvault::open(m_key, blob, &plain) == pinvault::Ok
        && wallet::readDocuments(plain, &removed) && removed.size() == 1 && indexOf(removed[0].id) < 0)
        m_removed.swap(removed);
    else
        ::unlink(file.c_str());
    pinvault::wipe(&plain);
    wipeDocuments(&removed);
}

void DocumentStore::unlinkPhotos(const Document &document) const
{
    if (!document.frontFile.empty())
        ::unlink(photoPath(document.frontFile).c_str());
    if (!document.backFile.empty())
        ::unlink(photoPath(document.backFile).c_str());
}

bool DocumentStore::setPhoto(const std::string &id, bool front, const std::string &jpeg)
{
    const int i = indexOf(id);
    std::string name;
    if (i < 0 || !writePhotoFile(m_directory, m_key, jpeg, &name))
        return false;
    std::vector<Document> next = m_documents;
    Document &d = next[static_cast<size_t>(i)];
    std::string &slot = front ? d.frontFile : d.backFile;
    const std::string old = slot;
    slot = name;
    if (!commit(&next)) {
        ::unlink(photoPath(name).c_str());
        return false;
    }
    if (!old.empty())
        ::unlink(photoPath(old).c_str());
    return true;
}

bool DocumentStore::removePhoto(const std::string &id, bool front)
{
    const int i = indexOf(id);
    if (i < 0)
        return false;
    std::vector<Document> next = m_documents;
    Document &d = next[static_cast<size_t>(i)];
    std::string &slot = front ? d.frontFile : d.backFile;
    const std::string old = slot;
    if (old.empty())
        return true;
    slot.clear();
    if (!commit(&next))
        return false;
    ::unlink(photoPath(old).c_str());
    return true;
}

bool DocumentStore::photo(const std::string &id, bool front, std::string *jpeg) const
{
    const int i = indexOf(id);
    if (i < 0)
        return false;
    const Document &d = m_documents[static_cast<size_t>(i)];
    return readPhotoFile(m_directory, m_key, front ? d.frontFile : d.backFile, jpeg);
}

bool DocumentStore::readPhotoFile(const std::string &directory, const pinvault::DataKey &key,
                                  const std::string &name, std::string *jpeg)
{
    std::string blob, plain;
    if (name.empty() || !readFile(directory + "/" + name + ".pho", &blob)
        || pinvault::open(key, blob, &plain) != pinvault::Ok)
        return false;
    const bool ok = plain.size() > NameSize && plain.compare(0, NameSize, name) == 0;
    if (ok)
        jpeg->assign(plain, NameSize, std::string::npos);
    pinvault::wipe(&plain);
    return ok;
}

bool DocumentStore::writePhotoFile(const std::string &directory, const pinvault::DataKey &key,
                                   const std::string &jpeg, std::string *name)
{
    std::string fresh;
    if (jpeg.empty() || !randomName(&fresh))
        return false;
    std::string plain, blob;
    plain.reserve(fresh.size() + jpeg.size());
    plain.append(fresh).append(jpeg);
    const bool sealed = pinvault::seal(key, plain, &blob) == pinvault::Ok;
    pinvault::wipe(&plain);
    if (!sealed || !writeFile(directory + "/" + fresh + ".pho", blob))
        return false;
    name->swap(fresh);
    return true;
}

void DocumentStore::deletePhotoFile(const std::string &directory, const std::string &name)
{
    ::unlink((directory + "/" + name + ".pho").c_str());
}

bool DocumentStore::adopt(const std::vector<Document> &documents)
{
    std::vector<Document> next = m_documents;
    bool wasRemoved = false;
    for (size_t i = 0; i < documents.size(); ++i) {
        if (documents[i].id.empty() || indexOf(documents[i].id) >= 0)
            return false;
        wasRemoved = wasRemoved || (!m_removed.empty() && m_removed[0].id == documents[i].id);
        next.push_back(documents[i]);
    }
    if (!commit(&next))
        return false;
    if (wasRemoved) {
        ::unlink(path("removed.bin").c_str());
        unlinkPhotos(m_removed[0]);
        wipeDocuments(&m_removed);
    }
    return true;
}

// Removes photos the list does not mention (an interrupted replace or delete) and side files.
void DocumentStore::removeOrphans() const
{
    DIR *dir = ::opendir(m_directory.c_str());
    if (!dir)
        return;
    std::vector<std::string> orphans;
    while (struct dirent *entry = ::readdir(dir)) {
        const std::string name(entry->d_name);
        bool orphan = endsWith(name, ".new") || endsWith(name, ".pho");
        for (size_t i = 0; i < m_documents.size() && orphan; ++i)
            orphan = name != m_documents[i].frontFile + ".pho" && name != m_documents[i].backFile + ".pho";
        for (size_t i = 0; i < m_removed.size() && orphan; ++i)
            orphan = name != m_removed[i].frontFile + ".pho" && name != m_removed[i].backFile + ".pho";
        if (orphan)
            orphans.push_back(name);
    }
    ::closedir(dir);
    for (size_t i = 0; i < orphans.size(); ++i)
        ::unlink(path(orphans[i]).c_str());
}
