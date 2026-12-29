# ADR-0003: Encrypted ID documents behind a PIN

- Status: accepted (2026-12-24)

## Context
Wallet10 stores reference copies of personal documents: photos and a few fields. They must not be readable by someone who
picks up the phone, or from files copied off it. AuthBerry needs the same protection for its secrets.

## Decision
- **Shared module.** `app/src/PinVault.*` is the same file as in AuthBerry (change it in both). It uses Mbed TLS 3.6, no own ciphers.
- **Envelope.** A random 256-bit data key encrypts everything with AES-256-GCM. The PIN only wraps that key
  (PBKDF2-HMAC-SHA256, random salt, iterations measured on the phone for about one second). A PIN change rewrites one small file.
- **Storage.** `DocumentStore` keeps an encrypted list and one encrypted file per photo in the app's private folder, not in the
  card database. Files are replaced atomically. The data key and the list are in memory only while unlocked.
- **PIN.** At least 6 characters, letters allowed. After 5 wrong tries there is a wait that doubles from 30 seconds to 15 minutes.
- **Locking.** The documents lock 5 minutes after leaving the app or the screen turning off (0, 1, 5 or 15 minutes, user's choice).
- **Photos.** The app's own camera page saves into the app's private folder, encrypts, and removes the plain file. Leftovers are
  removed at start. A picture picked from the gallery stays there unencrypted, and the app says so.
- **Undo.** The last deleted document can be restored for 24 hours, also after locking, until another one is deleted.
  It stays encrypted on disk; the first unlock after 24 hours removes it with its photos.
- **Backup.** Documents are not part of the JSON backup, and the app says so after a backup. *Encrypted backup* (0.3.0) writes
  them with their photos to one `.w10d` file in Documents/Wallet10. The file has its own random key, wrapped with a separate
  password (at least 10 characters, about two seconds of PBKDF2), because it is meant to leave the phone. A checksum tells a
  damaged file from a wrong password. Restoring only adds missing documents. Format: `app/src/DocumentBackup.h`.
- **Forgotten PIN.** No recovery, except from a backup; all documents can be deleted to start again.

## Limits
- Whoever copies the files (root, for example) can guess PINs offline. Iterations only slow this down, so a short numeric PIN is weak.
- Deleting a file does not guarantee that flash storage forgets it, including the plain photo that exists for a moment while shooting.
- Card photos (the "Front photo" and "Back photo" of a loyalty card) are not encrypted. ID photos belong under Documents.
- A copy does not legally replace the document.
