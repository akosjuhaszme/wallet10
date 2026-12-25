// SPDX-License-Identifier: MIT
#include "wallet/CatimaImporter.h"

#include <cctype>
#include <stdlib.h>

namespace wallet {

namespace {

struct CsvRecord {
    std::vector<std::string> fields;
};

std::vector<CsvRecord> parseCsvRecords(const std::string &csv)
{
    std::vector<CsvRecord> records;
    CsvRecord currentRecord;
    std::string currentField;
    bool inQuotes = false;

    for (std::string::size_type i = 0; i < csv.size(); ++i) {
        char ch = csv[i];

        if (inQuotes) {
            if (ch == '"') {
                if (i + 1 < csv.size() && csv[i + 1] == '"') {
                    currentField.push_back('"');
                    ++i;
                } else {
                    inQuotes = false;
                }
            } else {
                currentField.push_back(ch);
            }
        } else {
            if (ch == '"') {
                inQuotes = true;
            } else if (ch == ',') {
                currentRecord.fields.push_back(currentField);
                currentField.clear();
            } else if (ch == '\r') {
                if (i + 1 < csv.size() && csv[i + 1] == '\n') {
                    ++i;
                }
                currentRecord.fields.push_back(currentField);
                currentField.clear();
                records.push_back(currentRecord);
                currentRecord.fields.clear();
            } else if (ch == '\n') {
                currentRecord.fields.push_back(currentField);
                currentField.clear();
                records.push_back(currentRecord);
                currentRecord.fields.clear();
            } else {
                currentField.push_back(ch);
            }
        }
    }

    if (inQuotes || !currentField.empty() || !currentRecord.fields.empty()) {
        currentRecord.fields.push_back(currentField);
        records.push_back(currentRecord);
    }

    return records;
}

std::string trim(const std::string &str)
{
    std::string::size_type start = 0;
    while (start < str.size() && (str[start] == ' ' || str[start] == '\t' ||
                                  str[start] == '\r' || str[start] == '\n')) {
        ++start;
    }
    std::string::size_type end = str.size();
    while (end > start && (str[end - 1] == ' ' || str[end - 1] == '\t' ||
                           str[end - 1] == '\r' || str[end - 1] == '\n')) {
        --end;
    }
    return str.substr(start, end - start);
}

bool parsePoints(const std::string &str, int64_t *outPoints)
{
    std::string trimmed = trim(str);
    if (trimmed.empty()) {
        return false;
    }

    std::string::size_type idx = 0;
    bool negative = false;
    if (trimmed[0] == '-') {
        negative = true;
        idx = 1;
    } else if (trimmed[0] == '+') {
        idx = 1;
    }

    if (idx >= trimmed.size()) {
        return false;
    }

    if (trimmed.size() - idx > 18) {
        return false; // would overflow
    }

    int64_t val = 0;
    for (; idx < trimmed.size(); ++idx) {
        char c = trimmed[idx];
        if (c < '0' || c > '9') {
            return false;
        }
        val = val * 10 + (c - '0');
    }

    *outPoints = negative ? -val : val;
    return true;
}

uint32_t parseHexColor(const std::string &colorStr, bool *ok)
{
    std::string s = trim(colorStr);
    if (!s.empty() && s[0] == '#') {
        s = s.substr(1);
    }

    // Catima writes the signed decimal of an Android colour; "-1754827" has 8 characters too.
    if ((s.size() == 6 || s.size() == 8) && s[0] != '-') {
        uint32_t val = 0;
        for (std::string::size_type i = 0; i < s.size(); ++i) {
            char c = s[i];
            uint32_t digit = 0;
            if (c >= '0' && c <= '9') {
                digit = static_cast<uint32_t>(c - '0');
            } else if (c >= 'a' && c <= 'f') {
                digit = static_cast<uint32_t>(c - 'a' + 10);
            } else if (c >= 'A' && c <= 'F') {
                digit = static_cast<uint32_t>(c - 'A' + 10);
            } else {
                *ok = false;
                return 0;
            }
            val = (val << 4) | digit;
        }

        *ok = true;
        if (s.size() == 6) {
            return 0xFF000000u | val;
        }
        return val;
    }

    char *endPtr = NULL;
    long long parsedLong = strtoll(s.c_str(), &endPtr, 10);
    if (endPtr != s.c_str() && *endPtr == '\0') {
        *ok = true;
        uint32_t raw = static_cast<uint32_t>(parsedLong);
        if ((raw & 0xFF000000u) == 0) {
            raw |= 0xFF000000u;
        }
        return raw;
    }

    *ok = false;
    return 0;
}

std::string toLower(const std::string &str)
{
    std::string lower;
    for (std::string::size_type i = 0; i < str.size(); ++i) {
        lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(str[i]))));
    }
    return lower;
}

BarcodeFormat mapBarcodeType(const std::string &typeStr, bool *known)
{
    *known = true;
    std::string upper;
    for (std::string::size_type i = 0; i < typeStr.size(); ++i) {
        upper.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(typeStr[i]))));
    }

    if (upper == "EAN_13" || upper == "EAN13") {
        return BarcodeEan13;
    }
    if (upper == "EAN_8" || upper == "EAN8") {
        return BarcodeEan8;
    }
    if (upper == "UPC_A" || upper == "UPCA") {
        return BarcodeUpcA;
    }
    if (upper == "UPC_E" || upper == "UPCE") {
        return BarcodeUpcE;
    }
    if (upper == "CODABAR") {
        return BarcodeCodabar;
    }
    if (upper == "ITF") {
        return BarcodeItf;
    }
    if (upper == "CODE_128" || upper == "CODE128") {
        return BarcodeCode128;
    }
    if (upper == "CODE_39" || upper == "CODE39") {
        return BarcodeCode39;
    }
    if (upper == "QR_CODE" || upper == "QR" || upper == "QRCODE") {
        return BarcodeQr;
    }
    if (upper == "NONE" || upper == "TEXT" || upper.empty()) {
        return BarcodeNone;
    }

    *known = false;
    return BarcodeUnknown;
}

} // namespace

CatimaImportResult CatimaImporter::parse(const std::string &csvContent)
{
    CatimaImportResult result;
    std::vector<CsvRecord> records = parseCsvRecords(csvContent);

    std::vector<std::string> headers;
    bool readingCards = false;

    for (std::size_t r = 0; r < records.size(); ++r) {
        const CsvRecord &rec = records[r];
        if (rec.fields.empty() || (rec.fields.size() == 1 && trim(rec.fields[0]).empty())) {
            readingCards = false;
            headers.clear();
            continue;
        }

        if (rec.fields.size() == 1 && trim(rec.fields[0]).substr(0, 7) == "version") {
            continue;
        }

        if (headers.empty()) {
            bool hasCardColumns = false;
            for (std::size_t i = 0; i < rec.fields.size(); ++i) {
                std::string headerName = toLower(trim(rec.fields[i]));
                if (headerName == "barcode" || headerName == "barcodeid" ||
                    headerName == "barcodetype" || headerName == "title") {
                    hasCardColumns = true;
                    break;
                }
            }

            if (hasCardColumns) {
                headers = rec.fields;
                readingCards = true;
            }
            continue;
        }

        if (!readingCards) {
            continue;
        }

        Card card;
        std::string barcodeTypeStr;
        std::string cardId;
        std::string barcodeId;
        std::string store;

        for (std::size_t c = 0; c < headers.size() && c < rec.fields.size(); ++c) {
            std::string header = toLower(trim(headers[c]));
            const std::string &value = rec.fields[c];

            if (header == "title" || header == "name") {
                card.name = value;
            } else if (header == "store") {
                store = value;
            } else if (header == "issuer") {
                card.issuer = value;
            } else if (header == "cardid") {
                cardId = value;
            } else if (header == "barcode" || header == "barcodeid") {
                barcodeId = value;
            } else if (header == "barcodetype" || header == "type") {
                barcodeTypeStr = value;
            } else if (header == "headercolor" || header == "cardcolor" || header == "color") {
                if (!trim(value).empty()) {
                    bool ok = false;
                    uint32_t argb = parseHexColor(value, &ok);
                    if (ok) {
                        card.colorArgb = argb;
                    } else {
                        result.warnings.push_back("Card '" + card.name + "': unrecognized color format '" + value + "'");
                    }
                }
            } else if (header == "balance") {
                if (!trim(value).empty()) {
                    int64_t pts = 0;
                    if (parsePoints(value, &pts)) {
                        card.points = pts;
                    } else {
                        result.warnings.push_back("Card '" + card.name + "': non-numeric balance '" + value + "' ignored");
                    }
                }
            } else if (header == "note" || header == "notes") {
                card.notes = value;
            } else if (header == "url" || header == "website") {
                card.website = value;
            } else if ((header == "expiry" || header == "validfrom" || header == "balancetype") &&
                       !trim(value).empty()) {
                result.warnings.push_back("Card '" + (card.name.empty() ? store : card.name) +
                                          "': unsupported field '" + header + "' ignored");
            }
        }

        // Catima stores the shop name in "store"; a separate title column (older
        // exports, hand-written files) wins and the store becomes the issuer.
        if (card.name.empty()) {
            card.name = store;
        } else if (card.issuer.empty()) {
            card.issuer = store;
        }
        // "barcodeid" is the value encoded in the barcode when it differs from the card number.
        card.number = !barcodeId.empty() ? barcodeId : cardId;

        bool knownFormat = true;
        card.format = mapBarcodeType(barcodeTypeStr, &knownFormat);
        if (!knownFormat) {
            result.warnings.push_back("Card '" + card.name + "': unknown barcode type '" + barcodeTypeStr + "'");
        }

        if (card.name.empty() && !card.number.empty()) {
            card.name = card.number;
        }

        result.cards.push_back(card);
    }

    return result;
}

CatimaImportResult importCatimaCsv(const std::string &csvContent)
{
    return CatimaImporter::parse(csvContent);
}

} // namespace wallet
