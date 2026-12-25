// SPDX-License-Identifier: MIT
#include "wallet/Document.h"

#include <stdint.h>
#include <string.h>

namespace wallet {
namespace {

const uint32_t FormatVersion = 1;
const uint32_t FieldCount = 10;
const long SoonDays = 60;

void putU32(std::string *out, uint32_t value)
{
    out->push_back(static_cast<char>((value >> 24) & 0xFF));
    out->push_back(static_cast<char>((value >> 16) & 0xFF));
    out->push_back(static_cast<char>((value >> 8) & 0xFF));
    out->push_back(static_cast<char>(value & 0xFF));
}

void putField(std::string *out, const std::string &field)
{
    putU32(out, static_cast<uint32_t>(field.size()));
    out->append(field);
}

struct Reader {
    const std::string &data;
    size_t pos;
    explicit Reader(const std::string &d) : data(d), pos(0) {}

    bool u32(uint32_t *value)
    {
        if (data.size() - pos < 4)
            return false;
        const unsigned char *p = reinterpret_cast<const unsigned char *>(data.data()) + pos;
        *value = (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16)
                 | (static_cast<uint32_t>(p[2]) << 8) | static_cast<uint32_t>(p[3]);
        pos += 4;
        return true;
    }
    bool field(std::string *value)
    {
        uint32_t size = 0;
        if (!u32(&size) || data.size() - pos < size)
            return false;
        value->assign(data, pos, size);
        pos += size;
        return true;
    }
};

int digits(const std::string &s, size_t from, size_t count)
{
    int value = 0;
    for (size_t i = from; i < from + count; ++i) {
        if (s[i] < '0' || s[i] > '9')
            return -1;
        value = value * 10 + (s[i] - '0');
    }
    return value;
}

bool parseDate(const std::string &s, int *y, int *m, int *d)
{
    if (s.size() != 10 || s[4] != '-' || s[7] != '-')
        return false;
    *y = digits(s, 0, 4);
    *m = digits(s, 5, 2);
    *d = digits(s, 8, 2);
    if (*y < 1900 || *m < 1 || *m > 12 || *d < 1)
        return false;
    static const int monthDays[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    const bool leap = (*y % 4 == 0 && *y % 100 != 0) || *y % 400 == 0;
    return *d <= monthDays[*m - 1] + ((*m == 2 && leap) ? 1 : 0);
}

// Days since 1970-01-01 in the Gregorian calendar.
long dayNumber(int y, int m, int d)
{
    if (m <= 2)
        --y;
    const long era = y / 400;
    const long yearOfEra = y - era * 400;
    const long dayOfYear = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const long dayOfEra = yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + dayOfYear;
    return era * 146097 + dayOfEra - 719468;
}

uint32_t tiffInt(const unsigned char *p, int bytes, bool little)
{
    uint32_t value = 0;
    for (int i = 0; i < bytes; ++i)
        value = (value << 8) | p[little ? bytes - 1 - i : i];
    return value;
}

int tiffOrientation(const unsigned char *t, size_t size)
{
    if (size < 8)
        return 1;
    const bool little = t[0] == 'I' && t[1] == 'I';
    if (!little && !(t[0] == 'M' && t[1] == 'M'))
        return 1;
    const size_t ifd = tiffInt(t + 4, 4, little);
    if (ifd > size || size - ifd < 2)
        return 1;
    const size_t entries = tiffInt(t + ifd, 2, little);
    for (size_t i = 0; i < entries; ++i) {
        const size_t at = ifd + 2 + i * 12;
        if (at + 12 > size)
            return 1;
        if (tiffInt(t + at, 2, little) == 0x0112) {
            const uint32_t value = tiffInt(t + at + 8, 2, little);
            return (value >= 1 && value <= 8) ? static_cast<int>(value) : 1;
        }
    }
    return 1;
}

} // namespace

std::string writeDocuments(const std::vector<Document> &documents)
{
    std::string out("W10D");
    putU32(&out, FormatVersion);
    putU32(&out, static_cast<uint32_t>(documents.size()));
    for (size_t i = 0; i < documents.size(); ++i) {
        const Document &d = documents[i];
        putU32(&out, FieldCount);
        putField(&out, d.id);
        putField(&out, d.type);
        putField(&out, d.title);
        putField(&out, d.number);
        putField(&out, d.holder);
        putField(&out, d.issuer);
        putField(&out, d.expiry);
        putField(&out, d.notes);
        putField(&out, d.frontFile);
        putField(&out, d.backFile);
    }
    return out;
}

bool readDocuments(const std::string &data, std::vector<Document> *out)
{
    if (out == 0 || data.size() < 4 || memcmp(data.data(), "W10D", 4) != 0)
        return false;
    Reader reader(data);
    reader.pos = 4;
    uint32_t version = 0;
    uint32_t count = 0;
    if (!reader.u32(&version) || version != FormatVersion || !reader.u32(&count))
        return false;
    std::vector<Document> documents;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t fields = 0;
        Document d;
        if (!reader.u32(&fields) || fields != FieldCount
            || !reader.field(&d.id) || !reader.field(&d.type) || !reader.field(&d.title)
            || !reader.field(&d.number) || !reader.field(&d.holder) || !reader.field(&d.issuer)
            || !reader.field(&d.expiry) || !reader.field(&d.notes)
            || !reader.field(&d.frontFile) || !reader.field(&d.backFile))
            return false;
        documents.push_back(d);
    }
    if (reader.pos != data.size())
        return false;
    out->swap(documents);
    return true;
}

bool isValidDate(const std::string &date)
{
    int y, m, d;
    return parseDate(date, &y, &m, &d);
}

long daysBetween(const std::string &from, const std::string &to)
{
    int y1, m1, d1, y2, m2, d2;
    if (!parseDate(from, &y1, &m1, &d1) || !parseDate(to, &y2, &m2, &d2))
        return 0;
    return dayNumber(y2, m2, d2) - dayNumber(y1, m1, d1);
}

ExpiryState expiryState(const Document &document, const std::string &today)
{
    if (!isValidDate(document.expiry) || !isValidDate(today))
        return ExpiryNone;
    const long left = daysBetween(today, document.expiry);
    if (left < 0)
        return ExpiryPassed;
    return left <= SoonDays ? ExpirySoon : ExpiryOk;
}

std::string calendarEvent(const std::string &uid, const std::string &now, const std::string &day,
                          const std::string &nextDay, const std::string &text)
{
    std::string line = "SUMMARY:";
    size_t used = line.size();
    for (size_t i = 0; i < text.size();) {
        std::string piece(1, text[i++]);
        const unsigned char first = static_cast<unsigned char>(piece[0]);
        if (first < 0x20)
            piece = first == '\n' ? "\\n" : " ";
        else if (first == '\\' || first == ';' || first == ',')
            piece.insert(piece.begin(), '\\');
        while (i < text.size() && (static_cast<unsigned char>(text[i]) & 0xC0) == 0x80)
            piece += text[i++]; // never fold inside a UTF-8 character
        if (used + piece.size() > 75) {
            line += "\r\n ";
            used = 1;
        }
        line += piece;
        used += piece.size();
    }
    std::string start = day, end = nextDay;
    start.erase(7, 1).erase(4, 1);
    end.erase(7, 1).erase(4, 1);
    return "BEGIN:VCALENDAR\r\nVERSION:2.0\r\nPRODID:-//Wallet10//EN\r\nBEGIN:VEVENT\r\nUID:" + uid
        + "\r\nDTSTAMP:" + now + "\r\nDTSTART;VALUE=DATE:" + start + "\r\nDTEND;VALUE=DATE:" + end + "\r\n" + line
        + "\r\nTRANSP:TRANSPARENT\r\nEND:VEVENT\r\nEND:VCALENDAR\r\n";
}

int jpegOrientation(const unsigned char *data, size_t size)
{
    if (data == 0 || size < 4 || data[0] != 0xFF || data[1] != 0xD8)
        return 1;
    size_t pos = 2;
    while (pos + 4 <= size && data[pos] == 0xFF) {
        const unsigned char marker = data[pos + 1];
        if (marker == 0xDA || marker == 0xD9)
            return 1;
        const size_t length = (static_cast<size_t>(data[pos + 2]) << 8) | data[pos + 3];
        if (length < 2 || length > size - pos - 2)
            return 1;
        if (marker == 0xE1 && length >= 8 && memcmp(data + pos + 4, "Exif\0\0", 6) == 0)
            return tiffOrientation(data + pos + 10, length - 8);
        pos += 2 + length;
    }
    return 1;
}

} // namespace wallet
