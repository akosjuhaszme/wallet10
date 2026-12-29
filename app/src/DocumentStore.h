// SPDX-License-Identifier: MIT
// Encrypted ID documents on disk. Plain C++/POSIX (no Qt), so the host tests cover it.
//
// Files in the store's directory (all mode 0600, replaced atomically):
//   vault.key    the PIN-wrapped data key (PinVault key file)
//   index.bin    sealed document list (wallet::writeDocuments)
//   removed.bin  the last deleted document, sealed like index.bin, for Undo (24 hours)
//   <name>.pho   sealed photo; plaintext = 32-character name + JPEG bytes, so that swapped
//                files are noticed
#ifndef DOCUMENTSTORE_H
#define DOCUMENTSTORE_H

#include "PinVault.h"
#include "wallet/Document.h"

#include <string>
#include <vector>

class DocumentStore
{
public:
    explicit DocumentStore(const std::string &directory);

    // True once a PIN has been set.
    bool hasVault() const;
    bool readKeyFile(std::string *keyFile) const;

    // First use: writes an empty list, then the key file. Leaves the store open.
    bool initialise(const pinvault::DataKey &key, const std::string &keyFile);
    // Replaces the key file (PIN change).
    bool replaceKeyFile(const std::string &keyFile);
    // Loads the list with the unwrapped key. False when it is missing or damaged.
    bool open(const pinvault::DataKey &key);
    bool isOpen() const { return m_key.valid; }
    // Forgets the key and everything decrypted.
    void lock();
    // Deletes the key and all documents, also while locked.
    bool destroy();

    const std::vector<wallet::Document> &documents() const { return m_documents; }
    bool find(const std::string &id, wallet::Document *out) const;
    // Adds (empty id; the new id is written back) or updates a document. The photos of a
    // stored document are kept, whatever the argument says about them.
    bool put(wallet::Document *document);
    // The last removed document can be restored until another one is removed, also after locking.
    // Its encrypted files are deleted by the first open() more than 24 hours after the removal.
    bool remove(const std::string &id);
    bool canRestore() const { return !m_removed.empty(); }
    std::string removedTitle() const { return m_removed.empty() ? std::string() : m_removed[0].title; }
    bool restoreRemoved();

    bool setPhoto(const std::string &id, bool front, const std::string &jpeg);
    bool removePhoto(const std::string &id, bool front);
    bool photo(const std::string &id, bool front, std::string *jpeg) const;

    // For the encrypted backup (DocumentBackup), which works beside the store on its own thread.
    const std::string &directory() const { return m_directory; }
    const pinvault::DataKey &key() const { return m_key; }
    // Adds documents whose photo files are already in the directory. One that is still kept for
    // Undo replaces the undo copy. False, with nothing changed, when an id is in the list.
    bool adopt(const std::vector<wallet::Document> &documents);
    // One photo file; writePhotoFile picks a new name.
    static bool readPhotoFile(const std::string &directory, const pinvault::DataKey &key,
                              const std::string &name, std::string *jpeg);
    static bool writePhotoFile(const std::string &directory, const pinvault::DataKey &key,
                               const std::string &jpeg, std::string *name);
    static void deletePhotoFile(const std::string &directory, const std::string &name);

private:
    DocumentStore(const DocumentStore &);
    DocumentStore &operator=(const DocumentStore &);

    std::string path(const std::string &name) const { return m_directory + "/" + name; }
    std::string photoPath(const std::string &name) const { return path(name + ".pho"); }
    int indexOf(const std::string &id) const;
    // Writes the list; on success it becomes the current one.
    bool commit(std::vector<wallet::Document> *next);
    bool writeRemoved(const std::vector<wallet::Document> &removed) const;
    void loadRemoved();
    void unlinkPhotos(const wallet::Document &document) const;
    void removeOrphans() const;

    std::string m_directory;
    pinvault::DataKey m_key;
    std::vector<wallet::Document> m_documents;
    std::vector<wallet::Document> m_removed; // at most one
};

#endif // DOCUMENTSTORE_H
