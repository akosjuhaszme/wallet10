// SPDX-License-Identifier: MIT
// Encrypted backup file of the ID documents, protected by its own password. Plain C++/POSIX
// (no Qt), safe to run on a worker thread: it touches the store's directory, never the store.
//
// File ("*.w10d", integers big-endian):
//   "W10B" | u32 version | PinVault key file (a new random key, wrapped with the backup password)
//   | blocks: u32 size, then a PinVault data blob with that key
//   | SHA-256 of everything before it (tells a damaged file from a wrong password)
// The first block is the document list (wallet::writeDocuments). One block per photo follows, in
// the order of the list, front before back: 32-character photo name + JPEG bytes.
#ifndef DOCUMENTBACKUP_H
#define DOCUMENTBACKUP_H

#include "PinVault.h"
#include "wallet/Document.h"

#include <stddef.h>
#include <string>
#include <vector>

namespace documentbackup {

enum Result {
    Ok = 0,
    WrongPassword,
    NotABackup,   // some other file, or written by a newer version
    Damaged,
    PhotoMissing, // a photo of the store cannot be read
    Failed        // reading or writing files
};

// Writes the documents and their photos, read from the store's directory with its key.
// `target` is replaced only when the new file is complete.
Result write(const std::string &target, const std::string &password, unsigned iterations,
             const std::vector<wallet::Document> &documents, const std::string &storeDirectory,
             const pinvault::DataKey &storeKey);

// Reads a backup. Documents whose id is in `present` are only counted in *already. The photos of
// the others are written to the store's directory under new names; the caller adds *added to the
// store's list. When it does not, the store removes the photos as orphans at the next unlock.
Result read(const std::string &source, const std::string &password,
            const std::vector<std::string> &present, const std::string &storeDirectory,
            const pinvault::DataKey &storeKey, std::vector<wallet::Document> *added, size_t *already);

} // namespace documentbackup

#endif // DOCUMENTBACKUP_H
