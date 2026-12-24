// SPDX-License-Identifier: MIT
// Host tests of the encrypted document store (needs the bundled Mbed TLS, see tests/vault/run.sh).
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include "DocumentStore.h"

#include <dirent.h>
#include <fstream>
#include <sstream>
#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>
#include <utime.h>

using wallet::Document;

namespace {

std::string freshDirectory()
{
    char name[] = "/tmp/wallet10-store-XXXXXX";
    return std::string(mkdtemp(name)) + "/documents";
}

std::vector<std::string> filesIn(const std::string &directory)
{
    std::vector<std::string> names;
    DIR *dir = opendir(directory.c_str());
    while (struct dirent *e = readdir(dir))
        if (e->d_name[0] != '.')
            names.push_back(directory + "/" + e->d_name);
    closedir(dir);
    return names;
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

void create(DocumentStore *store, const std::string &pin)
{
    pinvault::DataKey key;
    std::string keyFile;
    REQUIRE(pinvault::create(pin, 1000, &key, &keyFile) == pinvault::Ok);
    REQUIRE(store->initialise(key, keyFile));
}

pinvault::Result unlock(DocumentStore *store, const std::string &pin)
{
    pinvault::DataKey key;
    std::string keyFile;
    REQUIRE(store->readKeyFile(&keyFile));
    const pinvault::Result r = pinvault::unlock(keyFile, pin, &key);
    if (r != pinvault::Ok)
        return r;
    return store->open(key) ? pinvault::Ok : pinvault::Corrupt;
}

Document passport()
{
    Document d;
    d.type = "passport";
    d.title = "My passport";
    d.number = "SECRETNUMBER1";
    d.expiry = "2030-01-02";
    return d;
}

void makeUndoOld(const std::string &directory)
{
    struct utimbuf old;
    old.actime = old.modtime = time(0) - 25 * 60 * 60;
    REQUIRE(utime((directory + "/removed.bin").c_str(), &old) == 0);
}

const std::string Jpeg = "\xFF\xD8SECRETPICTURE" + std::string(1000000, 'p');

} // namespace

TEST_CASE("documents and photos survive lock and unlock, wrong PIN does not open them")
{
    const std::string dir = freshDirectory();
    std::string id;
    {
        DocumentStore store(dir);
        CHECK_FALSE(store.hasVault());
        create(&store, "482913");
        Document d = passport();
        REQUIRE(store.put(&d));
        id = d.id;
        CHECK(id.size() == 32);
        REQUIRE(store.setPhoto(id, true, Jpeg));
        REQUIRE(store.setPhoto(id, false, "back"));
        store.lock();
        CHECK_FALSE(store.isOpen());
        CHECK(store.documents().empty());
        std::string jpeg;
        CHECK_FALSE(store.photo(id, true, &jpeg));
        Document other = passport();
        CHECK_FALSE(store.put(&other));
    }
    DocumentStore store(dir);
    CHECK(store.hasVault());
    CHECK(unlock(&store, "482914") == pinvault::WrongPin);
    CHECK_FALSE(store.isOpen());
    REQUIRE(unlock(&store, "482913") == pinvault::Ok);
    Document d;
    REQUIRE(store.find(id, &d));
    CHECK(d.number == "SECRETNUMBER1");
    std::string jpeg;
    REQUIRE(store.photo(id, true, &jpeg));
    CHECK(jpeg == Jpeg);
    REQUIRE(store.photo(id, false, &jpeg));
    CHECK(jpeg == "back");
}

TEST_CASE("nothing readable reaches the disk and files are private")
{
    const std::string dir = freshDirectory();
    DocumentStore store(dir);
    create(&store, "482913");
    Document d = passport();
    REQUIRE(store.put(&d));
    REQUIRE(store.setPhoto(d.id, true, Jpeg));
    const std::vector<std::string> files = filesIn(dir);
    CHECK(files.size() == 3);
    for (size_t i = 0; i < files.size(); ++i) {
        const std::string data = contents(files[i]);
        CHECK(data.find("SECRET") == std::string::npos);
        CHECK(data.find("passport") == std::string::npos);
        struct stat st;
        REQUIRE(stat(files[i].c_str(), &st) == 0);
        CHECK((st.st_mode & 0777) == 0600);
    }
}

TEST_CASE("changing the PIN keeps the documents and retires the old PIN")
{
    const std::string dir = freshDirectory();
    DocumentStore store(dir);
    create(&store, "482913");
    Document d = passport();
    REQUIRE(store.put(&d));
    REQUIRE(store.setPhoto(d.id, true, Jpeg));

    std::string keyFile, newKeyFile;
    pinvault::DataKey key;
    REQUIRE(store.readKeyFile(&keyFile));
    REQUIRE(pinvault::unlock(keyFile, "482913", &key) == pinvault::Ok);
    REQUIRE(pinvault::rewrap(key, "new pin 7", 1000, &newKeyFile) == pinvault::Ok);
    REQUIRE(store.replaceKeyFile(newKeyFile));
    CHECK_FALSE(store.replaceKeyFile("rubbish"));

    CHECK(unlock(&store, "482913") == pinvault::WrongPin);
    REQUIRE(unlock(&store, "new pin 7") == pinvault::Ok);
    std::string jpeg;
    REQUIRE(store.photo(d.id, true, &jpeg));
    CHECK(jpeg == Jpeg);
}

TEST_CASE("editing keeps photos; replacing and deleting leaves no files behind")
{
    const std::string dir = freshDirectory();
    DocumentStore store(dir);
    create(&store, "482913");
    Document d = passport();
    REQUIRE(store.put(&d));
    REQUIRE(store.setPhoto(d.id, true, "one"));
    REQUIRE(store.setPhoto(d.id, true, "two"));
    REQUIRE(store.setPhoto(d.id, false, "back"));
    CHECK(filesIn(dir).size() == 4);

    Document edited = passport();
    edited.id = d.id;
    edited.title = "Renamed";
    REQUIRE(store.put(&edited));
    std::string jpeg;
    REQUIRE(store.photo(d.id, true, &jpeg));
    CHECK(jpeg == "two");

    REQUIRE(store.removePhoto(d.id, false));
    CHECK(filesIn(dir).size() == 3);
    REQUIRE(store.remove(d.id));
    makeUndoOld(dir);
    REQUIRE(unlock(&store, "482913") == pinvault::Ok);
    CHECK(filesIn(dir).size() == 2);
    CHECK_FALSE(store.canRestore());
    CHECK(store.documents().empty());
    CHECK_FALSE(store.setPhoto(d.id, true, "three"));
    Document missing = passport();
    missing.id = "unknown";
    CHECK_FALSE(store.put(&missing));
}

TEST_CASE("the last deleted document can be restored with its photos until the next delete or 24 hours")
{
    const std::string dir = freshDirectory();
    DocumentStore store(dir);
    create(&store, "482913");
    CHECK_FALSE(store.restoreRemoved());
    Document a = passport(), b = passport();
    REQUIRE(store.put(&a));
    REQUIRE(store.put(&b));
    REQUIRE(store.setPhoto(a.id, true, "front a"));
    REQUIRE(store.setPhoto(a.id, false, "back a"));
    REQUIRE(store.setPhoto(b.id, true, "front b"));

    REQUIRE(store.remove(a.id));
    CHECK(store.canRestore());
    CHECK(store.removedTitle() == "My passport");
    CHECK(store.documents().size() == 1);
    std::string jpeg;
    CHECK_FALSE(store.photo(a.id, true, &jpeg));
    REQUIRE(store.restoreRemoved());
    CHECK_FALSE(store.canRestore());
    CHECK_FALSE(store.restoreRemoved());
    // Restored for good: it is still there after locking and unlocking.
    store.lock();
    REQUIRE(unlock(&store, "482913") == pinvault::Ok);
    Document d;
    REQUIRE(store.find(a.id, &d));
    CHECK(d.number == "SECRETNUMBER1");
    REQUIRE(store.photo(a.id, true, &jpeg));
    CHECK(jpeg == "front a");
    REQUIRE(store.photo(a.id, false, &jpeg));
    CHECK(jpeg == "back a");

    REQUIRE(store.remove(a.id));
    REQUIRE(store.remove(b.id));
    CHECK(filesIn(dir).size() == 4); // key, list, undo copy, front b
    // Undo still works after locking.
    store.lock();
    CHECK_FALSE(store.canRestore());
    REQUIRE(unlock(&store, "482913") == pinvault::Ok);
    CHECK(store.canRestore());
    REQUIRE(store.restoreRemoved());
    CHECK(store.find(b.id, &d));
    CHECK_FALSE(store.find(a.id, &d));
    REQUIRE(store.photo(b.id, true, &jpeg));
    CHECK(jpeg == "front b");
    CHECK(filesIn(dir).size() == 3);

    // An undo copy of a document that is in the list (the app died half way) is dropped.
    REQUIRE(store.remove(b.id));
    const std::string copy = contents(dir + "/removed.bin");
    CHECK(copy.find("SECRET") == std::string::npos);
    REQUIRE(store.restoreRemoved());
    overwrite(dir + "/removed.bin", copy);
    REQUIRE(unlock(&store, "482913") == pinvault::Ok);
    CHECK_FALSE(store.canRestore());
    REQUIRE(store.photo(b.id, true, &jpeg));

    REQUIRE(store.remove(b.id));
    REQUIRE(store.destroy());
    CHECK(filesIn(dir).empty());
}

TEST_CASE("tampering is noticed")
{
    const std::string dir = freshDirectory();
    DocumentStore store(dir);
    create(&store, "482913");
    Document d = passport();
    REQUIRE(store.put(&d));
    REQUIRE(store.setPhoto(d.id, true, "front"));
    REQUIRE(store.setPhoto(d.id, false, "back"));
    REQUIRE(store.find(d.id, &d));
    const std::string front = dir + "/" + d.frontFile + ".pho", back = dir + "/" + d.backFile + ".pho";
    const std::string frontData = contents(front);
    overwrite(front, contents(back));
    std::string jpeg = "untouched";
    CHECK_FALSE(store.photo(d.id, true, &jpeg));
    std::string flipped = frontData;
    flipped[flipped.size() / 2] ^= 1;
    overwrite(front, flipped);
    CHECK_FALSE(store.photo(d.id, true, &jpeg));
    CHECK(jpeg == "untouched");

    std::string index = contents(dir + "/index.bin");
    index[index.size() - 1] ^= 1;
    overwrite(dir + "/index.bin", index);
    CHECK(unlock(&store, "482913") == pinvault::Corrupt);
    CHECK_FALSE(store.isOpen());
}

TEST_CASE("orphans go on unlock, reset removes everything and allows a new PIN")
{
    const std::string dir = freshDirectory();
    DocumentStore store(dir);
    create(&store, "482913");
    Document d = passport();
    REQUIRE(store.put(&d));
    REQUIRE(store.setPhoto(d.id, true, "front"));
    overwrite(dir + "/0123.pho", "left over");
    overwrite(dir + "/index.bin.new", "left over");
    REQUIRE(unlock(&store, "482913") == pinvault::Ok);
    CHECK(filesIn(dir).size() == 3);

    store.lock();
    REQUIRE(store.destroy());
    CHECK(filesIn(dir).empty());
    CHECK_FALSE(store.hasVault());
    create(&store, "another");
    CHECK(store.isOpen());
}
