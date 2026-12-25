// SPDX-License-Identifier: MIT
#include "doctest.h"

#include "wallet/Document.h"

using namespace wallet;

namespace {

Document sample()
{
    Document d;
    d.id = "0011aabb";
    d.type = "passport";
    d.title = "\xC3\x9Atlev\xC3\xA9l";
    d.number = "BA1234567";
    d.holder = "Teszt Elek";
    d.issuer = "HU";
    d.expiry = "2031-05-06";
    d.notes = std::string("line 1\nline 2\0x", 15);
    d.frontFile = "f00d";
    return d;
}

std::string jpegWithOrientation(bool little, int value)
{
    std::string tiff = little ? std::string("II\x2A\0\x08\0\0\0", 8) : std::string("MM\0\x2A\0\0\0\x08", 8);
    if (little) {
        tiff += std::string("\x01\0\x12\x01\x03\0\x01\0\0\0", 10);
        tiff += static_cast<char>(value);
        tiff += std::string("\0\0\0", 3);
    } else {
        tiff += std::string("\0\x01\x01\x12\0\x03\0\0\0\x01\0", 11);
        tiff += static_cast<char>(value);
        tiff += std::string("\0\0", 2);
    }
    const std::string exif = std::string("Exif\0\0", 6) + tiff;
    std::string jpeg("\xFF\xD8\xFF\xE0\0\x04zz\xFF\xE1", 10);
    jpeg += '\0';
    jpeg += static_cast<char>(exif.size() + 2);
    return jpeg + exif + "\xFF\xD9";
}

int orientation(const std::string &s)
{
    return jpegOrientation(reinterpret_cast<const unsigned char *>(s.data()), s.size());
}

} // namespace

TEST_CASE("document list survives a round trip")
{
    std::vector<Document> in;
    in.push_back(sample());
    in.push_back(Document());
    std::vector<Document> out;
    REQUIRE(readDocuments(writeDocuments(in), &out));
    REQUIRE(out.size() == 2);
    CHECK(out[0].id == in[0].id);
    CHECK(out[0].type == in[0].type);
    CHECK(out[0].title == in[0].title);
    CHECK(out[0].number == in[0].number);
    CHECK(out[0].holder == in[0].holder);
    CHECK(out[0].issuer == in[0].issuer);
    CHECK(out[0].expiry == in[0].expiry);
    CHECK(out[0].notes == in[0].notes);
    CHECK(out[0].frontFile == "f00d");
    CHECK(out[0].backFile == "");
}

TEST_CASE("damaged document lists are refused and leave the output alone")
{
    std::vector<Document> in;
    in.push_back(sample());
    const std::string good = writeDocuments(in);
    std::vector<Document> out(3);
    for (size_t size = 0; size < good.size(); ++size)
        CHECK_FALSE(readDocuments(good.substr(0, size), &out));
    CHECK_FALSE(readDocuments(good + "x", &out));
    std::string newer = good;
    newer[7] = 2;
    CHECK_FALSE(readDocuments(newer, &out));
    std::string hugeField = good;
    hugeField[16] = '\xFF';
    CHECK_FALSE(readDocuments(hugeField, &out));
    CHECK(out.size() == 3);
}

TEST_CASE("dates are checked against the calendar")
{
    CHECK(isValidDate("2028-02-29"));
    CHECK_FALSE(isValidDate("2027-02-29"));
    CHECK_FALSE(isValidDate("2100-02-29"));
    CHECK(isValidDate("2000-02-29"));
    CHECK_FALSE(isValidDate("2027-13-01"));
    CHECK_FALSE(isValidDate("2027-1-01"));
    CHECK_FALSE(isValidDate("2027-01-0x"));
    CHECK_FALSE(isValidDate(""));
}

TEST_CASE("days between dates")
{
    CHECK(daysBetween("2026-12-24", "2026-12-24") == 0);
    CHECK(daysBetween("2026-12-24", "2027-01-01") == 8);
    CHECK(daysBetween("2028-02-28", "2028-03-01") == 2);
    CHECK(daysBetween("2027-03-01", "2027-02-28") == -1);
    CHECK(daysBetween("2000-01-01", "2400-01-01") == 146097);
}

TEST_CASE("expiry state")
{
    Document d;
    CHECK(expiryState(d, "2026-12-24") == ExpiryNone);
    d.expiry = "2026-12-23";
    CHECK(expiryState(d, "2026-12-24") == ExpiryPassed);
    d.expiry = "2026-12-24";
    CHECK(expiryState(d, "2026-12-24") == ExpirySoon);
    d.expiry = "2027-02-22";
    CHECK(expiryState(d, "2026-12-24") == ExpirySoon);
    d.expiry = "2027-02-23";
    CHECK(expiryState(d, "2026-12-24") == ExpiryOk);
}

TEST_CASE("calendar event")
{
    const std::string ics = calendarEvent("x@wallet10", "20261225T080000Z", "2030-12-31", "2031-01-01", "A, b;\nc\\");
    CHECK(ics.find("\r\nDTSTART;VALUE=DATE:20301231\r\nDTEND;VALUE=DATE:20310101\r\n") != std::string::npos);
    CHECK(ics.find("\r\nSUMMARY:A\\, b\\;\\nc\\\\\r\n") != std::string::npos);

    std::string text, unfolded;
    for (int i = 0; i < 60; ++i)
        text += "\xC3\xA9x";
    const std::string folded = calendarEvent("x", "20261225T080000Z", "2030-12-31", "2031-01-01", text);
    size_t start = 0;
    while (start < folded.size()) {
        const size_t end = folded.find("\r\n", start);
        REQUIRE(end != std::string::npos);
        CHECK(end - start <= 75);
        CHECK((static_cast<unsigned char>(folded[start + (folded[start] == ' ' ? 1 : 0)]) & 0xC0) != 0x80);
        unfolded += folded[start] == ' ' ? folded.substr(start + 1, end - start - 1) : "\n" + folded.substr(start, end - start);
        start = end + 2;
    }
    CHECK(unfolded.find("\nSUMMARY:" + text + "\n") != std::string::npos);
}

TEST_CASE("EXIF orientation")
{
    CHECK(orientation(jpegWithOrientation(true, 6)) == 6);
    CHECK(orientation(jpegWithOrientation(false, 8)) == 8);
    CHECK(orientation(jpegWithOrientation(true, 9)) == 1);
    CHECK(orientation("not a jpeg") == 1);
    const std::string full = jpegWithOrientation(true, 6);
    for (size_t size = 0; size < full.size() - 6; ++size)
        CHECK(orientation(full.substr(0, size)) == 1);
}
