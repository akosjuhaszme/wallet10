// SPDX-License-Identifier: MIT
// An ID document (reference copy) and its binary list format.
// The list is only ever written to disk encrypted; see docs/adr/0003-encrypted-documents.md.
#ifndef WALLET_DOCUMENT_H
#define WALLET_DOCUMENT_H

#include <stddef.h>
#include <string>
#include <vector>

namespace wallet {

struct Document {
    std::string id;         // random hex, unique in the list
    std::string type;       // "id", "passport", "driving", "student", "health", "address", "other"
    std::string title;      // shown in the list
    std::string number;
    std::string holder;
    std::string issuer;     // country or authority
    std::string expiry;     // "YYYY-MM-DD", empty when the document does not expire
    std::string notes;
    std::string frontFile;  // name of the encrypted photo file, empty when there is none
    std::string backFile;
};

// Binary list: "W10D", u32 version, u32 count, then per document u32 field count and
// length-prefixed UTF-8 fields. All integers are big-endian.
std::string writeDocuments(const std::vector<Document> &documents);
// False (and an untouched *out) for damaged data or a newer format version.
bool readDocuments(const std::string &data, std::vector<Document> *out);

// "YYYY-MM-DD" with a real calendar day, years 1900-9999.
bool isValidDate(const std::string &date);
// Days from one valid date to another; negative when `to` is earlier.
long daysBetween(const std::string &from, const std::string &to);

enum ExpiryState { ExpiryNone, ExpiryOk, ExpirySoon, ExpiryPassed };
// "Soon" is 60 days or less. The document is still valid on its expiry date.
ExpiryState expiryState(const Document &document, const std::string &today);

// An iCalendar file with one all-day event. `day` and `nextDay` are valid dates; `now` is
// "YYYYMMDDTHHMMSSZ". The text is escaped and its lines are folded as RFC 5545 asks.
std::string calendarEvent(const std::string &uid, const std::string &now, const std::string &day,
                          const std::string &nextDay, const std::string &text);

// EXIF orientation (1-8) of a JPEG file; 1 when absent or unreadable.
int jpegOrientation(const unsigned char *data, size_t size);

} // namespace wallet

#endif // WALLET_DOCUMENT_H
