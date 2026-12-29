// SPDX-License-Identifier: MIT
// Host tests of the encrypted backup of the documents.
#include "doctest.h"

#include "DocumentBackup.h"
#include "DocumentStore.h"

#include <dirent.h>
#include <fstream>
#include <sstream>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

using namespace documentbackup;
using wallet::Document;

namespace {

const unsigned Rounds = 1000;
const char Password[] = "correct horse battery";

std::string tempDirectory()
{
    char name[] = "/tmp/wallet10-backup-XXXXXX";
    return mkdtemp(name);
}

std::string contents(const std::string &path)
{
    std::ifstream in(path.c_str(), std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
}

void overwrite(const std::string &path, const std::string &data)
{
    std::ofstream(path.c_str(), std::ios::binary | std::ios::trunc) << data;
}

int count(const std::string &directory)
{
    int n = 0;
    DIR *dir = opendir(directory.c_str());
    while (struct dirent *e = readdir(dir))
        n += e->d_name[0] != '.';
    closedir(dir);
    return n;
}

struct Phone {
    std::string root, file;
    DocumentStore store;
    Phone() : root(tempDirectory()), file(root + "/backup.w10d"), store(root + "/documents")
    {
        pinvault::DataKey key;
        std::string keyFile;
        REQUIRE(pinvault::create("482913", Rounds, &key, &keyFile) == pinvault::Ok);
        REQUIRE(store.initialise(key, keyFile));
    }
    std::string add(const std::string &title, const std::string &front, const std::string &back)
    {
        Document d;
        d.type = "passport";
        d.title = title;
        d.number = "SECRETNUMBER";
        d.notes = "\xC3\xA1rv\xC3\xADzt\xC5\xB1r\xC5\x91";
        REQUIRE(store.put(&d));
        if (!front.empty())
            REQUIRE(store.setPhoto(d.id, true, front));
        if (!back.empty())
            REQUIRE(store.setPhoto(d.id, false, back));
        return d.id;
    }
    Result save(const char *password = Password)
    {
        return write(file, password, Rounds, store.documents(), store.directory(), store.key());
    }
    Result load(const std::string &source, size_t *added, size_t *already, const char *password = Password)
    {
        std::vector<std::string> present;
        for (size_t i = 0; i < store.documents().size(); ++i)
            present.push_back(store.documents()[i].id);
        std::vector<Document> fresh;
        const Result r = read(source, password, present, store.directory(), store.key(), &fresh, already);
        *added = fresh.size();
        if (r == Ok && !fresh.empty())
            REQUIRE(store.adopt(fresh));
        return r;
    }
    std::string photo(const std::string &id, bool front)
    {
        std::string jpeg;
        return store.photo(id, front, &jpeg) ? jpeg : std::string("none");
    }
};

const std::string Big = "SECRETPICTURE" + std::string(700000, 'x');

} // namespace

TEST_CASE("a backup opens on another phone with every field and photo")
{
    Phone a, b;
    const std::string one = a.add("Passport", Big, "back one");
    const std::string two = a.add("Card", "", "back two");
    const std::string three = a.add("Plain", "", "");
    REQUIRE(a.save() == Ok);
    CHECK(count(a.root) == 2); // no side file is left
    const std::string raw = contents(a.file);
    CHECK(raw.find("SECRET") == std::string::npos);
    CHECK(raw.find("Passport") == std::string::npos);

    const std::string own = b.add("Own", "own front", "");
    size_t added = 0, already = 0;
    REQUIRE(b.load(a.file, &added, &already) == Ok);
    CHECK(added == 3);
    CHECK(already == 0);
    CHECK(b.store.documents().size() == 4);
    Document d;
    REQUIRE(b.store.find(one, &d));
    CHECK(d.title == "Passport");
    CHECK(d.number == "SECRETNUMBER");
    CHECK(d.notes == "\xC3\xA1rv\xC3\xADzt\xC5\xB1r\xC5\x91");
    CHECK(b.photo(one, true) == Big);
    CHECK(b.photo(one, false) == "back one");
    CHECK(b.photo(two, true) == "none");
    CHECK(b.photo(two, false) == "back two");
    CHECK(b.photo(three, true) == "none");
    CHECK(b.photo(own, true) == "own front");

    // Still there after locking, and a second restore adds nothing.
    std::string keyFile;
    pinvault::DataKey key;
    REQUIRE(b.store.readKeyFile(&keyFile));
    REQUIRE(pinvault::unlock(keyFile, "482913", &key) == pinvault::Ok);
    REQUIRE(b.store.open(key));
    CHECK(b.photo(one, true) == Big);
    const int files = count(b.store.directory());
    REQUIRE(b.load(a.file, &added, &already) == Ok);
    CHECK(added == 0);
    CHECK(already == 3);
    CHECK(count(b.store.directory()) == files);
}

TEST_CASE("restoring never changes a document that is in the list")
{
    Phone a;
    const std::string one = a.add("Old title", "old front", "");
    const std::string two = a.add("Second", "second front", "");
    REQUIRE(a.save() == Ok);
    Document d;
    REQUIRE(a.store.find(one, &d));
    d.title = "New title";
    REQUIRE(a.store.put(&d));
    REQUIRE(a.store.setPhoto(one, true, "new front"));
    REQUIRE(a.store.remove(two));

    size_t added = 0, already = 0;
    REQUIRE(a.load(a.file, &added, &already) == Ok);
    CHECK(added == 1);
    CHECK(already == 1);
    REQUIRE(a.store.find(one, &d));
    CHECK(d.title == "New title");
    CHECK(a.photo(one, true) == "new front");
    CHECK(a.photo(two, true) == "second front");
    // The deleted one is back in the list, so Undo must not bring it back twice.
    CHECK_FALSE(a.store.canRestore());
    CHECK(count(a.store.directory()) == 4); // key, list, two photos
}

TEST_CASE("wrong password, other files and damage are told apart and leave nothing behind")
{
    Phone a, b;
    a.add("Passport", "front", "back");
    a.add("Card", Big, "");
    REQUIRE(a.save() == Ok);
    size_t added = 0, already = 0;
    CHECK(b.load(a.file, &added, &already, "correct horse batterz") == WrongPassword);
    CHECK(b.load(a.root + "/none.w10d", &added, &already) == Failed);

    const std::string good = contents(a.file);
    const std::string bad = a.root + "/bad.w10d";
    overwrite(bad, "");
    CHECK(b.load(bad, &added, &already) == NotABackup);
    overwrite(bad, std::string(5000, 'x'));
    CHECK(b.load(bad, &added, &already) == NotABackup);
    std::string newer = good;
    newer[7] = 2;
    overwrite(bad, newer);
    CHECK(b.load(bad, &added, &already) == NotABackup);
    const size_t cuts[] = { 131, 132, 133, 200, 400, good.size() / 2, good.size() - 33, good.size() - 1 };
    for (size_t i = 0; i < sizeof cuts / sizeof cuts[0]; ++i) {
        overwrite(bad, good.substr(0, cuts[i]));
        const Result r = b.load(bad, &added, &already);
        CHECK((r == Damaged || r == NotABackup));
    }
    const size_t flips[] = { 8, 12, 50, 99, 104, 300, good.size() / 2, good.size() - 1 };
    for (size_t i = 0; i < sizeof flips / sizeof flips[0]; ++i) {
        std::string s = good;
        s[flips[i]] = char(s[flips[i]] ^ 1);
        overwrite(bad, s);
        CHECK(b.load(bad, &added, &already) == Damaged);
    }
    CHECK(added == 0);
    CHECK(b.store.documents().empty());
    CHECK(count(b.store.directory()) == 2); // key and list only
}

TEST_CASE("an unreadable photo or folder stops the backup and keeps the old file")
{
    Phone a;
    const std::string id = a.add("Passport", "front", "");
    REQUIRE(a.save() == Ok);
    const std::string before = contents(a.file);
    Document d;
    REQUIRE(a.store.find(id, &d));
    overwrite(a.store.directory() + "/" + d.frontFile + ".pho", "damaged");
    CHECK(a.save() == PhotoMissing);
    CHECK(contents(a.file) == before);
    CHECK(count(a.root) == 2);
    CHECK(write(a.root + "/no/such/folder.w10d", Password, Rounds, a.store.documents(), a.store.directory(),
                a.store.key()) == Failed);
}

TEST_CASE("a locked store cannot take documents in")
{
    Phone a, b;
    a.add("Passport", "front", "");
    REQUIRE(a.save() == Ok);
    std::vector<Document> fresh;
    size_t already = 0;
    REQUIRE(read(a.file, Password, std::vector<std::string>(), b.store.directory(), b.store.key(), &fresh, &already) == Ok);
    b.store.lock();
    CHECK_FALSE(b.store.adopt(fresh));
    CHECK(read(a.file, Password, std::vector<std::string>(), b.store.directory(), b.store.key(), &fresh, &already) == Failed);
}
