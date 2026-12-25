#include "doctest.h"
#include "wallet/CatimaImporter.h"

using namespace wallet;

TEST_CASE("catima import basic export format")
{
    const std::string csv =
        "version 2\n"
        "\n"
        "id,name\n"
        "1,Supermarket\n"
        "\n"
        "_id,store,title,barcode,barcodeType,cardColor,balance,note,url\n"
        "\"101\",\"Shop A\",\"Club Card\",\"12345670\",\"EAN_8\",\"#FF5722\",\"150\",\"VIP member\",\"https://example.com\"\n"
        "\"102\",\"Coffee Inc\",\"Loyalty\",\"987654321012\",\"EAN_13\",\"#4CAF50\",\"\",\"\",\"\"\n";

    CatimaImportResult result = CatimaImporter::parse(csv);

    CHECK(result.warnings.empty());
    CHECK(result.cards.size() == 2);

    if (result.cards.size() >= 2) {
        CHECK(result.cards[0].issuer == "Shop A");
        CHECK(result.cards[0].name == "Club Card");
        CHECK(result.cards[0].number == "12345670");
        CHECK(result.cards[0].format == BarcodeEan8);
        CHECK(result.cards[0].colorArgb == 0xFFFF5722u);
        CHECK(result.cards[0].points == 150);
        CHECK(result.cards[0].notes == "VIP member");
        CHECK(result.cards[0].website == "https://example.com");

        CHECK(result.cards[1].issuer == "Coffee Inc");
        CHECK(result.cards[1].name == "Loyalty");
        CHECK(result.cards[1].number == "987654321012");
        CHECK(result.cards[1].format == BarcodeEan13);
        CHECK(result.cards[1].colorArgb == 0xFF4CAF50u);
        CHECK(result.cards[1].points == 0);
    }
}

TEST_CASE("catima import barcode formats mapping")
{
    const std::string csv =
        "title,barcode,barcodeType\n"
        "EAN13 card,111,EAN_13\n"
        "EAN8 card,222,EAN_8\n"
        "UPCA card,333,UPC_A\n"
        "Code128 card,444,CODE_128\n"
        "Code39 card,555,CODE_39\n"
        "QR card,666,QR_CODE\n"
        "None card,777,NONE\n"
        "Custom card,888,PDF_417\n";

    CatimaImportResult result = importCatimaCsv(csv);

    CHECK(result.cards.size() == 8);
    if (result.cards.size() == 8) {
        CHECK(result.cards[0].format == BarcodeEan13);
        CHECK(result.cards[1].format == BarcodeEan8);
        CHECK(result.cards[2].format == BarcodeUpcA);
        CHECK(result.cards[3].format == BarcodeCode128);
        CHECK(result.cards[4].format == BarcodeCode39);
        CHECK(result.cards[5].format == BarcodeQr);
        CHECK(result.cards[6].format == BarcodeNone);
        CHECK(result.cards[7].format == BarcodeUnknown);
    }

    CHECK(result.warnings.size() == 1);
    if (!result.warnings.empty()) {
        CHECK(result.warnings[0].find("PDF_417") != std::string::npos);
    }
}

TEST_CASE("catima import multiline quoted fields and escaped quotes")
{
    const std::string csv =
        "title,barcode,barcodeType,note\r\n"
        "\"Multi\nLine\r\nCard\",\"CODE1\",\"CODE_128\",\"He said: \"\"Hello\"\" to everyone\"\r\n";

    CatimaImportResult result = importCatimaCsv(csv);

    CHECK(result.cards.size() == 1);
    if (!result.cards.empty()) {
        CHECK(result.cards[0].name == "Multi\nLine\r\nCard");
        CHECK(result.cards[0].number == "CODE1");
        CHECK(result.cards[0].format == BarcodeCode128);
        CHECK(result.cards[0].notes == "He said: \"Hello\" to everyone");
    }
}

TEST_CASE("catima import balance warning for non-numeric balance")
{
    const std::string csv =
        "title,barcode,barcodeType,balance\n"
        "Bonus Card,12345,CODE_128,$12.50\n"
        "Valid Card,67890,CODE_128,42\n";

    CatimaImportResult result = importCatimaCsv(csv);

    CHECK(result.cards.size() == 2);
    if (result.cards.size() >= 2) {
        CHECK(result.cards[0].points == 0);
        CHECK(result.cards[1].points == 42);
    }

    CHECK(result.warnings.size() == 1);
    if (!result.warnings.empty()) {
        CHECK(result.warnings[0].find("$12.50") != std::string::npos);
    }
}

TEST_CASE("catima import real-style v2 export with lower-case headers")
{
    const std::string csv =
        "2\n"
        "\n"
        "_id\n"
        "Groceries\n"
        "\n"
        "_id,store,note,validfrom,expiry,balance,balancetype,cardid,barcodeid,barcodetype,headercolor,starstatus,lastused,archive\n"
        "1,Corner Shop,,,,25,,4006381333931,,EAN_13,-16777216,0,,0\n"
        "2,Book Store,,,1767225600000,,,ABC-123,ABC123,CODE_128,,0,,0\n"
        "\n"
        "cardId,groupId\n"
        "1,Groceries\n";

    CatimaImportResult result = importCatimaCsv(csv);

    CHECK(result.cards.size() == 2);
    if (result.cards.size() == 2) {
        CHECK(result.cards[0].name == "Corner Shop");
        CHECK(result.cards[0].number == "4006381333931");
        CHECK(result.cards[0].format == BarcodeEan13);
        CHECK(result.cards[0].colorArgb == 0xFF000000u);
        CHECK(result.cards[0].points == 25);

        CHECK(result.cards[1].name == "Book Store");
        CHECK(result.cards[1].number == "ABC123");
        CHECK(result.cards[1].format == BarcodeCode128);
    }

    CHECK(result.warnings.size() == 1);
    if (!result.warnings.empty()) {
        CHECK(result.warnings[0].find("expiry") != std::string::npos);
    }
}

TEST_CASE("catima import reads signed decimal colours of every length")
{
    const std::string csv =
        "_id,store,cardid,barcodetype,headercolor,balance\n"
        "1,Red,1,CODE_128,-1754827,1\n"      // 8 characters, like a hex colour
        "2,Nearly white,2,CODE_128,-65281,99999999999999999999\n"   // 6 characters
        "3,Blue,3,CODE_128,-14776091,3\n";
    const CatimaImportResult result = importCatimaCsv(csv);
    CHECK(result.cards.size() == 3);
    if (result.cards.size() == 3) {
        CHECK(result.cards[0].colorArgb == 0xFFE53935u);
        CHECK(result.cards[1].colorArgb == 0xFFFF00FFu);
        CHECK(result.cards[2].colorArgb == 0xFF1E88E5u);
        CHECK(result.cards[1].points == 0);
    }
    CHECK(result.warnings.size() == 1); // the balance does not fit
}

TEST_CASE("catima import maps UPC_E")
{
    const CatimaImportResult result = importCatimaCsv("title,barcode,barcodeType\nUPCE card,01234565,UPC_E\n");
    REQUIRE(result.cards.size() == 1);
    CHECK(result.cards[0].format == BarcodeUpcE);
    CHECK(result.warnings.empty());
}
