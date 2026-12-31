/**
 * @file    Database_test.cpp
 * @ingroup tests
 * @brief   Test of a SQLiteCpp Database.
 *
 * Copyright (c) 2012-2026 Sebastien Rombauts (sebastien.rombauts@gmail.com)
 *
 * Distributed under the MIT License (MIT) (See accompanying file LICENSE.txt
 * or copy at http://opensource.org/licenses/MIT)
 */

#include <SQLiteCpp/Database.h>
#include <SQLiteCpp/Column.h>
#include <SQLiteCpp/Exception.h>

#include <sqlite3.h> // for SQLITE_ERROR and SQLITE_VERSION_NUMBER

#include <gtest/gtest.h>

#ifdef SQLITECPP_HAVE_STD_EXPERIMENTAL_FILESYSTEM
#include <experimental/filesystem>
#elif defined(SQLITECPP_HAVE_STD_FILESYSTEM)
#include <filesystem>
#endif

#include <climits>
#include <cstddef>
#include <cstdint>
#include <stdio.h>
#include <fstream>
#include <initializer_list>
#include <ios>
#include <string>
#include <type_traits>
#include <utility>

#ifdef SQLITECPP_ENABLE_ASSERT_HANDLER
#include <SQLiteCpp/Assertion.h>
#include <iostream>

namespace SQLite
{
/// definition of the assertion handler enabled when SQLITECPP_ENABLE_ASSERT_HANDLER is defined in the project (CMakeList.txt)
void assertion_failed(const char* apFile, const int apLine, const char* apFunc, const char* apExpr, const char* apMsg)
{
    // TODO: unit test that this assertion callback get called (already tested manually)
    std::cout << "assertion_failed(" << apFile << ", " << apLine << ", " << apFunc << ", " << apExpr << ", " << apMsg << ")\n";
}
}
#endif

// Keep the SQLite::Header public field types fixed-width across supported platforms.
static_assert(
    std::is_same_v<decltype(SQLite::Header::headerStr), std::uint8_t[16]> &&
    std::is_same_v<decltype(SQLite::Header::fileFormatWriteVersion), std::uint8_t> &&
    std::is_same_v<decltype(SQLite::Header::fileFormatReadVersion), std::uint8_t> &&
    std::is_same_v<decltype(SQLite::Header::reservedSpaceBytes), std::uint8_t> &&
    std::is_same_v<decltype(SQLite::Header::maxEmbeddedPayloadFrac), std::uint8_t> &&
    std::is_same_v<decltype(SQLite::Header::minEmbeddedPayloadFrac), std::uint8_t> &&
    std::is_same_v<decltype(SQLite::Header::leafPayloadFrac), std::uint8_t>,
    "SQLite::Header byte fields must use std::uint8_t");

static_assert(
    std::is_same_v<decltype(SQLite::Header::pageSizeBytes), std::uint32_t> &&
    std::is_same_v<decltype(SQLite::Header::fileChangeCounter), std::uint32_t> &&
    std::is_same_v<decltype(SQLite::Header::databaseSizePages), std::uint32_t> &&
    std::is_same_v<decltype(SQLite::Header::firstFreelistTrunkPage), std::uint32_t> &&
    std::is_same_v<decltype(SQLite::Header::totalFreelistPages), std::uint32_t> &&
    std::is_same_v<decltype(SQLite::Header::schemaCookie), std::uint32_t> &&
    std::is_same_v<decltype(SQLite::Header::schemaFormatNumber), std::uint32_t> &&
    std::is_same_v<decltype(SQLite::Header::defaultPageCacheSizeBytes), std::uint32_t> &&
    std::is_same_v<decltype(SQLite::Header::largestBTreePageNumber), std::uint32_t> &&
    std::is_same_v<decltype(SQLite::Header::databaseTextEncoding), std::uint32_t> &&
    std::is_same_v<decltype(SQLite::Header::userVersion), std::uint32_t> &&
    std::is_same_v<decltype(SQLite::Header::incrementalVaccumMode), std::uint32_t> &&
    std::is_same_v<decltype(SQLite::Header::applicationId), std::uint32_t> &&
    std::is_same_v<decltype(SQLite::Header::versionValidFor), std::uint32_t> &&
    std::is_same_v<decltype(SQLite::Header::sqliteVersion), std::uint32_t>,
    "SQLite::Header multi-byte fields must use std::uint32_t");

// NOTE on macOS FindSQLite3 find an unrelated sqlite3.h from Mono.framework that doesn't match the actual package version!
#if defined(SQLITECPP_INTERNAL_SQLITE) || !defined(__APPLE__)
TEST(SQLiteCpp, version)
{
    EXPECT_STREQ(SQLITE_VERSION,        SQLite::VERSION);
    EXPECT_EQ   (SQLITE_VERSION_NUMBER, SQLite::VERSION_NUMBER);
    EXPECT_STREQ(SQLITE_VERSION,        SQLite::getLibVersion());
    EXPECT_EQ   (SQLITE_VERSION_NUMBER, SQLite::getLibVersionNumber());
}
#endif

TEST(Database, ctorExecCreateDropExist)
{
    remove("test.db3");
    {
        // Try to open a non-existing database
        std::string filename = "test.db3";
        EXPECT_THROW(SQLite::Database not_found(filename), SQLite::Exception);

        // Create a new database using a string or a std::filesystem::path if using c++17 and a
        // compatible compiler
        #ifdef SQLITECPP_HAVE_STD_FILESYSTEM
            SQLite::Database db(std::filesystem::path("test.db3"), SQLite::OPEN_READWRITE|SQLite::OPEN_CREATE);
        #else
            SQLite::Database db("test.db3", SQLite::OPEN_READWRITE|SQLite::OPEN_CREATE);
        #endif // have std::filesystem

        EXPECT_STREQ("test.db3", db.getFilename().c_str());
        EXPECT_FALSE(db.tableExists("test"));
        EXPECT_FALSE(db.tableExists(std::string("test")));
        EXPECT_EQ(0, db.getLastInsertRowid());

        EXPECT_EQ(0, db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, value TEXT)"));
        EXPECT_TRUE(db.tableExists("test"));
        EXPECT_TRUE(db.tableExists(std::string("test")));
        EXPECT_EQ(0, db.getLastInsertRowid());

        EXPECT_EQ(0, db.exec("DROP TABLE IF EXISTS test"));
        EXPECT_FALSE(db.tableExists("test"));
        EXPECT_FALSE(db.tableExists(std::string("test")));
        EXPECT_EQ(0, db.getLastInsertRowid());
    } // Close DB test.db3
    remove("test.db3");
}

SQLite::Database DatabaseBuilder(const char* apName)
{
    return SQLite::Database(apName, SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
}

TEST(Database, moveConstructor)
{
    remove("test.db3");
    {
        // Create a new database, using the move constructor
        SQLite::Database db = DatabaseBuilder("test.db3");
        EXPECT_FALSE(db.tableExists("test"));
        EXPECT_TRUE(db.getHandle() != NULL);
        SQLite::Database moved = std::move(db);
        EXPECT_TRUE(db.getHandle() == NULL);
        EXPECT_TRUE(moved.getHandle() != NULL);
        EXPECT_FALSE(moved.tableExists("test"));
    } // Close DB test.db3
    remove("test.db3");
}

TEST(Database, createCloseReopen)
{
    remove("test.db3");
    {
        // Try to open the non-existing database
        EXPECT_THROW(SQLite::Database not_found("test.db3"), SQLite::Exception);

        // Create a new database
        SQLite::Database db("test.db3", SQLite::OPEN_READWRITE|SQLite::OPEN_CREATE);
        EXPECT_FALSE(db.tableExists("test"));
        db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, value TEXT)");
        EXPECT_TRUE(db.tableExists("test"));
    } // Close DB test.db3
    {
        // Reopen the database file
        SQLite::Database db("test.db3", SQLite::OPEN_READWRITE|SQLite::OPEN_CREATE);
        EXPECT_TRUE(db.tableExists("test"));
    } // Close DB test.db3
    remove("test.db3");
}

TEST(Database, inMemory)
{
    {
        // Create a new database
        SQLite::Database db(":memory:", SQLite::OPEN_READWRITE);
        EXPECT_FALSE(db.tableExists("test"));
        db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, value TEXT)");
        EXPECT_TRUE(db.tableExists("test"));
        // Create a new database: not shared with the above db
        SQLite::Database db2(":memory:");
        EXPECT_FALSE(db2.tableExists("test"));
    } // Close an destroy DBs
    {
        // Create a new database: no more "test" table
        SQLite::Database db(":memory:");
        EXPECT_FALSE(db.tableExists("test"));
    } // Close an destroy DB
}

TEST(Database, nullFilename)
{
    // A null filename must not invoke UB in the std::string member; SQLite treats a
    // null/empty filename as a private, temporary on-disk database.
    SQLite::Database db(nullptr, SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    EXPECT_STREQ("", db.getFilename().c_str());
    EXPECT_EQ(0, db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, value TEXT)"));
    EXPECT_TRUE(db.tableExists("test"));
}

TEST(Database, filenameOwnership)
{
    char filename[] = ":memory:";
    SQLite::Database fromPointer(filename);
    filename[0] = 'x';
    EXPECT_EQ(":memory:", fromPointer.getFilename());

    std::string name = ":memory:";
    SQLite::Database fromString(name);
    name.clear();
    EXPECT_EQ(":memory:", fromString.getFilename());

    SQLite::Database fromTemporary(std::string(":memory:"));
    EXPECT_EQ(":memory:", fromTemporary.getFilename());

    SQLite::Database fromEmptyString(std::string{}, SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    EXPECT_TRUE(fromEmptyString.getFilename().empty());
    EXPECT_EQ(0, fromEmptyString.exec("CREATE TABLE test (id INTEGER)"));
}

TEST(Database, constructorVfs)
{
    const sqlite3_vfs* pVfs = sqlite3_vfs_find(nullptr);
    ASSERT_NE(nullptr, pVfs);
    const std::string vfs(pVfs->zName);
    const char* pMissingVfs = "SQLiteCpp_nonexistent_test_vfs";
    ASSERT_EQ(nullptr, sqlite3_vfs_find(pMissingVfs));

    // The pointer overload uses nullptr for the default VFS; the string and path
    // overloads use an empty string. An explicit name must be passed to SQLite.
    const std::string filename = ":memory:";
    EXPECT_NO_THROW(SQLite::Database db(":memory:", SQLite::OPEN_READWRITE, 0, nullptr));
    EXPECT_NO_THROW(SQLite::Database db(":memory:", SQLite::OPEN_READWRITE, 0, pVfs->zName));
    EXPECT_THROW(SQLite::Database db(":memory:", SQLite::OPEN_READWRITE, 0, pMissingVfs), SQLite::Exception);
    EXPECT_NO_THROW(SQLite::Database db(filename, SQLite::OPEN_READWRITE, 0, std::string{}));
    EXPECT_NO_THROW(SQLite::Database db(filename, SQLite::OPEN_READWRITE, 0, vfs));
    EXPECT_THROW(SQLite::Database db(filename, SQLite::OPEN_READWRITE, 0, std::string(pMissingVfs)), SQLite::Exception);

#ifdef SQLITECPP_HAVE_STD_FILESYSTEM
    const auto path = std::filesystem::u8path(filename);
    EXPECT_NO_THROW(SQLite::Database db(path, SQLite::OPEN_READWRITE, 0, std::string{}));
    EXPECT_NO_THROW(SQLite::Database db(path, SQLite::OPEN_READWRITE, 0, vfs));
    EXPECT_THROW(SQLite::Database db(path, SQLite::OPEN_READWRITE, 0, std::string(pMissingVfs)), SQLite::Exception);
#endif
}

TEST(Database, backup)
{
    // Create a new in-memory database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE);
    EXPECT_FALSE(db.tableExists("test"));
    db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, value TEXT)");
    EXPECT_TRUE(db.tableExists("test"));

    // Export the data into a file
    remove("backup.db3");
    EXPECT_NO_THROW(db.backup("backup.db3", SQLite::Database::Save));

    // Trash the table
    db.exec("DROP TABLE test;");
    EXPECT_FALSE(db.tableExists("test"));

    // Import the data back from the file
    EXPECT_NO_THROW(db.backup("backup.db3", SQLite::Database::Load));
    remove("backup.db3");

    EXPECT_TRUE(db.tableExists("test"));
}

TEST(Database, backupLoadMissingFile)
{
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE);
    db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, value TEXT)");

    remove("missing.db3");
    EXPECT_THROW(db.backup("missing.db3", SQLite::Database::Load), SQLite::Exception);
    EXPECT_FALSE(std::ifstream("missing.db3").good());
    remove("missing.db3");

    EXPECT_TRUE(db.tableExists("test"));
}

#if SQLITE_VERSION_NUMBER >= 3007015 // SQLite v3.7.15 is first version with PRAGMA busy_timeout
TEST(Database, busyTimeout)
{
    {
        // Create a new database with default timeout of 0ms
        SQLite::Database db(":memory:");
        // Busy timeout default to 0ms: any contention between threads or process leads to SQLITE_BUSY error
        EXPECT_EQ(0, db.execAndGet("PRAGMA busy_timeout").getInt());

        // Set a non null busy timeout: any contention between threads will leads to as much retry as possible during the time
        db.setBusyTimeout(5000);
        EXPECT_EQ(5000, db.execAndGet("PRAGMA busy_timeout").getInt());

        // Reset timeout to 0
        db.setBusyTimeout(0);
        EXPECT_EQ(0, db.execAndGet("PRAGMA busy_timeout").getInt());
    }
    {
        // Create a new database with a non null busy timeout
        SQLite::Database db(":memory:", SQLite::OPEN_READWRITE, 5000);
        EXPECT_EQ(5000, db.execAndGet("PRAGMA busy_timeout").getInt());

        // Reset timeout to null
        db.setBusyTimeout(0);
        EXPECT_EQ(0, db.execAndGet("PRAGMA busy_timeout").getInt());
    }
    {
        // Create a new database with a non null busy timeout
        const std::string memory = ":memory:";
        SQLite::Database db(memory, SQLite::OPEN_READWRITE, 5000);
        EXPECT_EQ(5000, db.execAndGet("PRAGMA busy_timeout").getInt());

        // Reset timeout to null
        db.setBusyTimeout(0);
        EXPECT_EQ(0, db.execAndGet("PRAGMA busy_timeout").getInt());
    }
}
#endif // SQLITE_VERSION_NUMBER >= 3007015

TEST(Database, exec)
{
    // Create a new database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE);

    // Create a new table with an explicit "id" column aliasing the underlying rowid
    // NOTE: here exec() returns 0 only because it is the first statements since database connexion,
    //       but its return is an undefined value for "CREATE TABLE" statements.
    db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, value TEXT)");
    EXPECT_EQ(0, db.getChanges());
    EXPECT_EQ(0, db.getLastInsertRowid());
    EXPECT_EQ(0, db.getTotalChanges());

    // first row : insert the "first" text value into new row of id 1
    EXPECT_EQ(1, db.exec("INSERT INTO test VALUES (NULL, 'first')"));
    EXPECT_EQ(1, db.getChanges());
    EXPECT_EQ(1, db.getLastInsertRowid());
    EXPECT_EQ(1, db.getTotalChanges());

    // second row : insert the "second" text value into new row of id 2
    EXPECT_EQ(1, db.exec("INSERT INTO test VALUES (NULL, 'second')"));
    EXPECT_EQ(1, db.getChanges());
    EXPECT_EQ(2, db.getLastInsertRowid());
    EXPECT_EQ(2, db.getTotalChanges());

    // third row : insert the "third" text value into new row of id 3
    const std::string insert("INSERT INTO test VALUES (NULL, 'third')");
    EXPECT_EQ(1, db.exec(insert));
    EXPECT_EQ(1, db.getChanges());
    EXPECT_EQ(3, db.getLastInsertRowid());
    EXPECT_EQ(3, db.getTotalChanges());

    // update the second row : update text value to "second_updated"
    EXPECT_EQ(1, db.exec("UPDATE test SET value='second-updated' WHERE id='2'"));
    EXPECT_EQ(1, db.getChanges());
    EXPECT_EQ(3, db.getLastInsertRowid()); // last inserted row ID is still 3
    EXPECT_EQ(4, db.getTotalChanges());

    // delete the third row
    EXPECT_EQ(1, db.exec("DELETE FROM test WHERE id='3'"));
    EXPECT_EQ(1, db.getChanges());
    EXPECT_EQ(3, db.getLastInsertRowid());
    EXPECT_EQ(5, db.getTotalChanges());

    // drop the whole table, ie the two remaining columns
    // NOTE: here exec() returns 1, like the last time, as it is an undefined value for "DROP TABLE" statements
    db.exec("DROP TABLE IF EXISTS test");
    EXPECT_FALSE(db.tableExists("test"));
    EXPECT_EQ(5, db.getTotalChanges());

    // Re-Create the same table
    // NOTE: here exec() returns 1, like the last time, as it is an undefined value for "CREATE TABLE" statements
    db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, value TEXT)");
    EXPECT_EQ(5, db.getTotalChanges());

    // insert two rows with two *different* statements => returns only 1, ie. for the second INSERT statement
    EXPECT_EQ(1, db.exec("INSERT INTO test VALUES (NULL, 'first');INSERT INTO test VALUES (NULL, 'second');"));
    EXPECT_EQ(1, db.getChanges());
    EXPECT_EQ(2, db.getLastInsertRowid());
    EXPECT_EQ(7, db.getTotalChanges());

#if (SQLITE_VERSION_NUMBER >= 3007011)
    // insert two rows with only one statement (starting with SQLite 3.7.11) => returns 2
    EXPECT_EQ(2, db.exec("INSERT INTO test VALUES (NULL, 'third'), (NULL, 'fourth');"));
    EXPECT_EQ(2, db.getChanges());
    EXPECT_EQ(4, db.getLastInsertRowid());
    EXPECT_EQ(9, db.getTotalChanges());
#endif
}

TEST(Database, tryExec)
{
    // Create a new database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE);

    // Create a new table with an explicit "id" column aliasing the underlying rowid
    EXPECT_EQ(SQLite::OK, db.tryExec("CREATE TABLE test (id INTEGER PRIMARY KEY, value TEXT)"));
    EXPECT_EQ(0, db.getChanges());
    EXPECT_EQ(0, db.getLastInsertRowid());
    EXPECT_EQ(0, db.getTotalChanges());

    // first row : insert the "first" text value into new row of id 1
    EXPECT_EQ(SQLite::OK, db.tryExec("INSERT INTO test VALUES (NULL, 'first')"));
    EXPECT_EQ(1, db.getChanges());
    EXPECT_EQ(1, db.getLastInsertRowid());
    EXPECT_EQ(1, db.getTotalChanges());

    // second row : insert the "second" text value into new row of id 2
    EXPECT_EQ(SQLite::OK, db.tryExec("INSERT INTO test VALUES (NULL, 'second')"));
    EXPECT_EQ(1, db.getChanges());
    EXPECT_EQ(2, db.getLastInsertRowid());
    EXPECT_EQ(2, db.getTotalChanges());

    // third row : insert the "third" text value into new row of id 3
    const std::string insert("INSERT INTO test VALUES (NULL, 'third')");
    EXPECT_EQ(SQLite::OK, db.tryExec(insert));
    EXPECT_EQ(1, db.getChanges());
    EXPECT_EQ(3, db.getLastInsertRowid());
    EXPECT_EQ(3, db.getTotalChanges());

    // update the second row : update text value to "second_updated"
    EXPECT_EQ(SQLite::OK, db.tryExec("UPDATE test SET value='second-updated' WHERE id='2'"));
    EXPECT_EQ(1, db.getChanges());
    EXPECT_EQ(3, db.getLastInsertRowid()); // last inserted row ID is still 3
    EXPECT_EQ(4, db.getTotalChanges());

    // delete the third row
    EXPECT_EQ(SQLite::OK, db.tryExec("DELETE FROM test WHERE id='3'"));
    EXPECT_EQ(1, db.getChanges());
    EXPECT_EQ(3, db.getLastInsertRowid());
    EXPECT_EQ(5, db.getTotalChanges());

    // drop the whole table, ie the two remaining columns
    EXPECT_EQ(SQLite::OK, db.tryExec("DROP TABLE IF EXISTS test"));
    EXPECT_FALSE(db.tableExists("test"));
    EXPECT_EQ(5, db.getTotalChanges());

    // Re-Create the same table
    EXPECT_EQ(SQLite::OK, db.tryExec("CREATE TABLE test (id INTEGER PRIMARY KEY, value TEXT)"));
    EXPECT_EQ(5, db.getTotalChanges());

    // insert two rows with two *different* statements => only 1 change, ie. for the second INSERT statement
    EXPECT_EQ(SQLite::OK, db.tryExec("INSERT INTO test VALUES (NULL, 'first');INSERT INTO test VALUES (NULL, 'second');"));
    EXPECT_EQ(1, db.getChanges());
    EXPECT_EQ(2, db.getLastInsertRowid());
    EXPECT_EQ(7, db.getTotalChanges());

#if (SQLITE_VERSION_NUMBER >= 3007011)
    // insert two rows with only one statement (starting with SQLite 3.7.11)
    EXPECT_EQ(SQLite::OK, db.tryExec("INSERT INTO test VALUES (NULL, 'third'), (NULL, 'fourth');"));
    EXPECT_EQ(2, db.getChanges());
    EXPECT_EQ(4, db.getLastInsertRowid());
    EXPECT_EQ(9, db.getTotalChanges());
#endif
}

TEST(Database, execAndGet)
{
    // Create a new database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE);

    // Create a new table with an explicit "id" column aliasing the underlying rowid
    db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, value TEXT, weight INTEGER)");

    // insert a few rows
    EXPECT_EQ(1, db.exec("INSERT INTO test VALUES (NULL, 'first',  3)"));
    EXPECT_EQ(1, db.exec("INSERT INTO test VALUES (NULL, 'second', 5)"));
    EXPECT_EQ(1, db.exec("INSERT INTO test VALUES (NULL, 'third',  7)"));

    // Get a single value result with an easy to use shortcut
    EXPECT_STREQ("second",  db.execAndGet("SELECT value FROM test WHERE id=2"));
    EXPECT_STREQ("third",   db.execAndGet("SELECT value FROM test WHERE weight=7"));
    const std::string query("SELECT weight FROM test WHERE value='first'");
    EXPECT_EQ(3,            db.execAndGet(query).getInt());
}

TEST(Database, rejectEmbeddedNulInSql)
{
    using namespace std::string_literals;
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    db.exec("CREATE TABLE test (id INTEGER)");
    const auto queries = {
        "\0INSERT INTO test VALUES (1);"s,
        "INSERT INTO test VALUES (1);\0INSERT INTO test VALUES (2);"s,
        "INSERT INTO test VALUES (1);\0"s,
        "\0"s,
    };

    static_assert(noexcept(db.tryExec(std::string{})), "tryExec must remain noexcept");
    for (const auto& query : queries)
    {
        EXPECT_THROW(db.exec(query), SQLite::Exception);
        EXPECT_EQ(0, db.getTotalChanges());
        EXPECT_EQ(SQLITE_MISUSE, db.tryExec(query));
        EXPECT_EQ(0, db.getTotalChanges());
    }
    EXPECT_EQ(0, db.execAndGet("SELECT count(*) FROM test").getInt());

    // Wrapper-side validation must not overwrite an existing SQLite error.
    ASSERT_EQ(SQLITE_ERROR, db.tryExec("SELECT * FROM missing"));
    EXPECT_EQ(SQLITE_MISUSE, db.tryExec("SELECT 1;\0"s));
    EXPECT_EQ(SQLITE_ERROR, db.getErrorCode());
    EXPECT_EQ(SQLITE_ERROR, db.getExtendedErrorCode());
    EXPECT_STREQ("no such table: missing", db.getErrorMsg());
    try
    {
        db.exec("SELECT 1;\0"s);
        FAIL() << "Expected SQLite::Exception";
    }
    catch (const SQLite::Exception& e)
    {
        EXPECT_EQ(SQLITE_MISUSE, e.getErrorCode());
    }

    // Valid scripts and C strings retain their original semantics.
    EXPECT_EQ(1, db.exec("INSERT INTO test VALUES (1); INSERT INTO test VALUES (2);"s));
    EXPECT_EQ(SQLITE_OK, db.tryExec("INSERT INTO test VALUES (3); INSERT INTO test VALUES (4);"s));
    EXPECT_EQ(1, db.exec("INSERT INTO test VALUES (5);\0INSERT INTO test VALUES (6);"));
    EXPECT_EQ(SQLITE_OK, db.tryExec("INSERT INTO test VALUES (7);\0INSERT INTO test VALUES (8);"));
    EXPECT_EQ(6, db.execAndGet("SELECT count(*) FROM test").getInt());
}

TEST(Database, execAndGetRejectEmbeddedNulInSql)
{
    using namespace std::string_literals;
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    db.exec("CREATE TABLE test (id INTEGER)");

    const auto queries = {
        "\0INSERT INTO test VALUES (1) RETURNING id;"s,
        "INSERT INTO test VALUES (1) RETURNING id;\0SELECT 2;"s,
        "INSERT INTO test VALUES (1) RETURNING id;\0"s,
        "\0"s,
    };
    for (const auto& query : queries)
    {
        EXPECT_THROW(db.execAndGet(query), SQLite::Exception);
        EXPECT_EQ(0, db.getTotalChanges());
    }
    EXPECT_EQ(0, db.execAndGet("SELECT count(*) FROM test").getInt());
    db.exec("PRAGMA foreign_keys=OFF");
    EXPECT_THROW(db.execAndGet("PRAGMA foreign_keys=ON;\0SELECT 1;"s), SQLite::Exception);
    EXPECT_EQ(0, db.execAndGet("PRAGMA foreign_keys").getInt());
    EXPECT_EQ(1, db.execAndGet("SELECT 1;"s).getInt());
    EXPECT_EQ(1, db.execAndGet("SELECT 1;\0SELECT 2;").getInt());
}

TEST(Database, execException)
{
    // Create a new database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE);
    EXPECT_EQ(SQLite::OK, db.getErrorCode());
    EXPECT_EQ(SQLite::OK, db.getExtendedErrorCode());

    // exception with SQL error: "no such table"
    EXPECT_THROW(db.exec("INSERT INTO test VALUES (NULL, 'first',  3)"), SQLite::Exception);
    EXPECT_EQ(SQLITE_ERROR, db.getErrorCode());
    EXPECT_EQ(SQLITE_ERROR, db.getExtendedErrorCode());
    EXPECT_STREQ("no such table: test", db.getErrorMsg());

    // Create a new table
    db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, value TEXT, weight INTEGER)");
    EXPECT_EQ(SQLite::OK, db.getErrorCode());
    EXPECT_EQ(SQLite::OK, db.getExtendedErrorCode());
    EXPECT_STREQ("not an error", db.getErrorMsg());

    // exception with SQL error: "table test has 3 columns but 2 values were supplied"
    EXPECT_THROW(db.exec("INSERT INTO test VALUES (NULL,  3)"), SQLite::Exception);
    EXPECT_EQ(SQLITE_ERROR, db.getErrorCode());
    EXPECT_EQ(SQLITE_ERROR, db.getExtendedErrorCode());
    EXPECT_STREQ("table test has 3 columns but 2 values were supplied", db.getErrorMsg());

    // exception with SQL error: "No row to get a column from"
    EXPECT_THROW(db.execAndGet("SELECT weight FROM test WHERE value='first'"), SQLite::Exception);

    EXPECT_EQ(1, db.exec("INSERT INTO test VALUES (NULL, 'first',  3)"));
    // exception with SQL error: "No row to get a column from"
    EXPECT_THROW(db.execAndGet("SELECT weight FROM test WHERE value='second'"), SQLite::Exception);

    // Add a row with more values than columns in the table: "table test has 3 columns but 4 values were supplied"
    EXPECT_THROW(db.exec("INSERT INTO test VALUES (NULL, 'first', 123, 0.123)"), SQLite::Exception);
    EXPECT_EQ(SQLITE_ERROR, db.getErrorCode());
    EXPECT_EQ(SQLITE_ERROR, db.getExtendedErrorCode());
    EXPECT_STREQ("table test has 3 columns but 4 values were supplied", db.getErrorMsg());
}

TEST(Database, tryExecError)
{
    // Create a new database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE);
    EXPECT_EQ(SQLite::OK, db.getErrorCode());
    EXPECT_EQ(SQLite::OK, db.getExtendedErrorCode());

    // Insert into nonexistent table: "no such table"
    EXPECT_EQ(SQLITE_ERROR, db.tryExec("INSERT INTO test VALUES (NULL, 'first',  3)"));
    EXPECT_EQ(SQLITE_ERROR, db.getErrorCode());
    EXPECT_EQ(SQLITE_ERROR, db.getExtendedErrorCode());
    EXPECT_STREQ("no such table: test", db.getErrorMsg());

    // Create a new table
    EXPECT_EQ(SQLite::OK, db.tryExec("CREATE TABLE test (id INTEGER PRIMARY KEY, value TEXT, weight INTEGER)"));
    EXPECT_EQ(SQLite::OK, db.getErrorCode());
    EXPECT_EQ(SQLite::OK, db.getExtendedErrorCode());
    EXPECT_STREQ("not an error", db.getErrorMsg());

    // Add a row with fewer values than columns in the table: "table test has 3 columns but 2 values were supplied"
    EXPECT_EQ(SQLITE_ERROR, db.tryExec("INSERT INTO test VALUES (NULL,  3)"));
    EXPECT_EQ(SQLITE_ERROR, db.getErrorCode());
    EXPECT_EQ(SQLITE_ERROR, db.getExtendedErrorCode());
    EXPECT_STREQ("table test has 3 columns but 2 values were supplied", db.getErrorMsg());

    // Add a row with more values than columns in the table: "table test has 3 columns but 4 values were supplied"
    EXPECT_EQ(SQLITE_ERROR, db.tryExec("INSERT INTO test VALUES (NULL, 'first', 123, 0.123)"));
    EXPECT_EQ(SQLITE_ERROR, db.getErrorCode());
    EXPECT_EQ(SQLITE_ERROR, db.getExtendedErrorCode());
    EXPECT_STREQ("table test has 3 columns but 4 values were supplied", db.getErrorMsg());

    // Create a first row
    EXPECT_EQ(SQLite::OK, db.tryExec("INSERT INTO test VALUES (NULL, 'first',  3)"));
    EXPECT_EQ(1, db.getLastInsertRowid());

    // Try to insert a new row with the same PRIMARY KEY: "UNIQUE constraint failed: test.id"
    EXPECT_EQ(SQLITE_CONSTRAINT, db.tryExec("INSERT INTO test VALUES (1, 'impossible', 456)"));
    EXPECT_EQ(SQLITE_CONSTRAINT, db.getErrorCode());
    EXPECT_EQ(SQLITE_CONSTRAINT_PRIMARYKEY, db.getExtendedErrorCode());
    EXPECT_STREQ("UNIQUE constraint failed: test.id", db.getErrorMsg());
}

// From https://stackoverflow.com/a/8283265/1163698 How can I create a user-defined function in SQLite?
static void firstchar(sqlite3_context *context, int argc, sqlite3_value **argv)
{
    if (argc == 1)
    {
        const unsigned char *text = sqlite3_value_text(argv[0]);
        if (text && text[0])
        {
            char result[2];
            result[0] = text[0]; result[1] = '\0';
            sqlite3_result_text(context, result, -1, SQLITE_TRANSIENT);
            return;
        }
    }
    sqlite3_result_null(context);
}

TEST(Database, createFunction)
{
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE);
    db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, value TEXT)");

    EXPECT_EQ(1, db.exec("INSERT INTO test VALUES (NULL, 'first')"));
    EXPECT_EQ(1, db.exec("INSERT INTO test VALUES (NULL, 'second')"));

    // exception with SQL error: "no such function: firstchar"
    EXPECT_THROW(db.exec("SELECT firstchar(value) FROM test WHERE id=1"), SQLite::Exception);

    db.createFunction("firstchar", 1, true, nullptr, &firstchar, nullptr, nullptr, nullptr);
    
    EXPECT_EQ(1, db.exec("SELECT firstchar(value) FROM test WHERE id=1"));
}

TEST(Database, loadExtension)
{
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE);

    // Try to load a non-existing extension (no dynamic library found)
    EXPECT_THROW(db.loadExtension("non-existing-extension", "entry-point"), SQLite::Exception);

#ifdef SQLITECPP_TEST_EXTENSION_PATH
    EXPECT_THROW(db.loadExtension(SQLITECPP_TEST_EXTENSION_PATH, "nonexistent_entry_point"), SQLite::Exception);
    EXPECT_NO_THROW(db.loadExtension(SQLITECPP_TEST_EXTENSION_PATH, "sqlite3_test_init"));
#endif
}

TEST(Database, getHeaderInfo)
{
    remove("test.db3");
    {
        // Call without passing a database file name
        EXPECT_THROW(SQLite::Database::getHeaderInfo(""),SQLite::Exception);

        // Call with a non-existent database
        EXPECT_THROW(SQLite::Database::getHeaderInfo("test.db3"), SQLite::Exception);

        // Simulate an incomplete header by writing garbage to a file
        {
            const unsigned char badData[] = "garbage...";
            const char* pBadData = reinterpret_cast<const char*>(&badData[0]);

            remove("short.db3");
            std::ofstream corruptDb;
            corruptDb.open("short.db3", std::ios::app | std::ios::binary);
            corruptDb.write(pBadData, sizeof(badData));
            corruptDb.close();

            EXPECT_THROW(SQLite::Database::getHeaderInfo("short.db3"), SQLite::Exception);
            remove("short.db3");
        }

        // Simulate a corrupt header by writing garbage to a file
        {
            const unsigned char badData[100] = "garbage...";
            const char* pBadData = reinterpret_cast<const char*>(&badData[0]);

            remove("corrupt.db3");
            std::ofstream corruptDb;
            corruptDb.open("corrupt.db3", std::ios::app | std::ios::binary);
            corruptDb.write(pBadData, sizeof(badData));
            corruptDb.close();

            EXPECT_THROW(SQLite::Database::getHeaderInfo("corrupt.db3"), SQLite::Exception);
            remove("corrupt.db3");
        }

        // Create a new database
        SQLite::Database db("test.db3", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
        db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, value TEXT)");

        // Set assorted SQLite header values using associated PRAGMA
        db.exec("PRAGMA main.user_version = 12345");
        db.exec("PRAGMA main.application_id = 2468");

        // Parse header fields from test database
        const SQLite::Header h = db.getHeaderInfo();

        //Test header values explicitly set via PRAGMA statements
        EXPECT_EQ(h.userVersion, 12345);
        EXPECT_EQ(h.applicationId, 2468);

        //Test header values with expected default values
        EXPECT_EQ(h.pageSizeBytes, 4096);
        EXPECT_EQ(h.fileFormatWriteVersion,1);
        EXPECT_EQ(h.fileFormatReadVersion,1);
        EXPECT_EQ(h.reservedSpaceBytes,0);
        EXPECT_EQ(h.maxEmbeddedPayloadFrac, 64);
        EXPECT_EQ(h.minEmbeddedPayloadFrac, 32);
        EXPECT_EQ(h.leafPayloadFrac, 32);
        EXPECT_EQ(h.fileChangeCounter, 3);
        EXPECT_EQ(h.databaseSizePages, 2);
        EXPECT_EQ(h.firstFreelistTrunkPage, 0);
        EXPECT_EQ(h.totalFreelistPages, 0);
        EXPECT_EQ(h.schemaCookie, 1);
        EXPECT_EQ(h.schemaFormatNumber, 4);
        EXPECT_EQ(h.defaultPageCacheSizeBytes, 0);
        EXPECT_EQ(h.largestBTreePageNumber, 0);
        EXPECT_EQ(h.databaseTextEncoding, 1);
        EXPECT_EQ(h.incrementalVaccumMode, 0);
        EXPECT_EQ(h.versionValidFor, 3);
// NOTE on macOS FindSQLite3 find an unrelated sqlite3.h from Mono.framework that doesn't match the actual package version!
#if defined(SQLITECPP_INTERNAL_SQLITE) || !defined(__APPLE__)
        EXPECT_EQ(h.sqliteVersion, SQLITE_VERSION_NUMBER);
#endif
    }
    remove("test.db3");
}

TEST(Database, getHeaderInfoMaxPageSize)
{
    remove("test.db3");
    {
        SQLite::Database db("test.db3", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
        db.exec("PRAGMA page_size = 65536");
        db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, value TEXT)");
        EXPECT_EQ(65536, db.execAndGet("PRAGMA page_size").getInt());

        const SQLite::Header h = db.getHeaderInfo();
        EXPECT_EQ(h.pageSizeBytes, 65536);
    }
    remove("test.db3");
}

TEST(Database, sqliteHeaderUtf8Filename)
{
    sqlite3_vfs* pVfs = sqlite3_vfs_find(nullptr);
    ASSERT_NE(nullptr, pVfs);

    std::uint64_t randomId = 0;
    sqlite3_randomness(static_cast<int>(sizeof(randomId)), &randomId);
    // Use explicit UTF-8 bytes to avoid compiler-dependent source encoding.
    const std::string filename =
        "SQLiteCpp_Header_UTF8_" + std::to_string(randomId) +
        "_\xE6\xB5\x8B\xE8\xAF\x95\xE6\x95\xB0\xE6\x8D\xAE\xE5\xBA\x93.db3";

    struct Utf8FileGuard
    {
        sqlite3_vfs* mpVfs;
        const char* mpFilename;

        ~Utf8FileGuard() noexcept
        {
            if ((nullptr != mpVfs) && (nullptr != mpVfs->xDelete))
            {
                (void)mpVfs->xDelete(mpVfs, mpFilename, 0);
            }
        }
    };

    const Utf8FileGuard guard{pVfs, filename.c_str()};

    {
        SQLite::Database db(filename, SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
        EXPECT_EQ(filename, db.getFilename());
        db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, value TEXT)");
        db.exec("PRAGMA main.user_version = 12345");

        EXPECT_NO_THROW(EXPECT_TRUE(SQLite::Database::hasSQLiteHeader(filename)));
        EXPECT_NO_THROW({
            const SQLite::Header h = db.getHeaderInfo();
            EXPECT_STREQ("SQLite format 3", reinterpret_cast<const char*>(h.headerStr));
            EXPECT_EQ(12345u, h.userVersion);
        });
    }

    // Reopen the same UTF-8 file using the pointer and filesystem path overloads.
    {
        SQLite::Database db(filename.c_str(), SQLite::OPEN_READONLY, 0, pVfs->zName);
        EXPECT_EQ(filename, db.getFilename());
        EXPECT_EQ(12345, db.execAndGet("PRAGMA main.user_version").getInt());
    }
#ifdef SQLITECPP_HAVE_STD_FILESYSTEM
    {
        SQLite::Database db(std::filesystem::u8path(filename), SQLite::OPEN_READONLY, 0, std::string(pVfs->zName));
        EXPECT_EQ(filename, db.getFilename());
        EXPECT_EQ(12345, db.execAndGet("PRAGMA main.user_version").getInt());
    }
#endif
}

TEST(Database, hasSQLiteHeader)
{
    remove("test.db3");
    {
        // Empty filename and non-existent file are reported as errors
        EXPECT_THROW(SQLite::Database::hasSQLiteHeader(""), SQLite::Exception);
        EXPECT_THROW(SQLite::Database::hasSQLiteHeader("test.db3"), SQLite::Exception);

        // A real SQLite database file has the expected signature
        {
            SQLite::Database db("test.db3", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
            db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, value TEXT)");
        }
        EXPECT_TRUE(SQLite::Database::hasSQLiteHeader("test.db3"));
        remove("test.db3");

        // A file shorter than the 16-byte header must not match and must not crash
        {
            const char shortData[] = "SQLite format";  // 13 bytes, no trailing NUL written
            remove("short.db3");
            std::ofstream shortDb;
            shortDb.open("short.db3", std::ios::trunc | std::ios::binary);
            shortDb.write(shortData, sizeof(shortData) - 1);
            shortDb.close();

            EXPECT_FALSE(SQLite::Database::hasSQLiteHeader("short.db3"));
            remove("short.db3");
        }

        // A 16-byte file with a garbage header does not match the magic string
        {
            const char garbage[16] = "garbage header";
            remove("garbage.db3");
            std::ofstream garbageDb;
            garbageDb.open("garbage.db3", std::ios::trunc | std::ios::binary);
            garbageDb.write(garbage, sizeof(garbage));
            garbageDb.close();

            EXPECT_FALSE(SQLite::Database::hasSQLiteHeader("garbage.db3"));
            remove("garbage.db3");
        }
    }
    remove("test.db3");
}

TEST(Database, isReadableWithoutKey)
{
    remove("test.db3");
    {
        // Empty filename and non-existent file are reported as errors
        EXPECT_THROW(SQLite::Database::isReadableWithoutKey(""), SQLite::Exception);
        EXPECT_THROW(SQLite::Database::isReadableWithoutKey("test.db3"), SQLite::Exception);

        // A real SQLite database can be read without a key
        {
            SQLite::Database db("test.db3", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
            db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, value TEXT)");
        }
        EXPECT_TRUE(SQLite::Database::isReadableWithoutKey("test.db3"));

        // Reproduce a plaintext header with unreadable (encrypted-like) contents.
        // Only the first 32 bytes are genuine SQLite header bytes.
        {
            char prefix[32] = {};
            std::ifstream plainDb("test.db3", std::ios::binary);
            plainDb.read(prefix, sizeof(prefix));
            ASSERT_EQ(static_cast<std::streamsize>(sizeof(prefix)), plainDb.gcount());

            std::ofstream disguisedDb("plaintext-header.db3", std::ios::trunc | std::ios::binary);
            disguisedDb.write(prefix, sizeof(prefix));
            const std::string unreadableData(8192 - sizeof(prefix), static_cast<char>(0xa5));
            disguisedDb.write(unreadableData.data(), static_cast<std::streamsize>(unreadableData.size()));
            disguisedDb.close();

            EXPECT_TRUE(SQLite::Database::hasSQLiteHeader("plaintext-header.db3"));
            EXPECT_FALSE(SQLite::Database::isReadableWithoutKey("plaintext-header.db3"));
            remove("plaintext-header.db3");
        }
        remove("test.db3");

        // SQLite accepts a zero-byte file as an empty unencrypted database.
        {
            std::ofstream emptyDb("empty.db3", std::ios::trunc | std::ios::binary);
            emptyDb.close();
            EXPECT_FALSE(SQLite::Database::hasSQLiteHeader("empty.db3"));
            EXPECT_TRUE(SQLite::Database::isReadableWithoutKey("empty.db3"));
            remove("empty.db3");
        }

        // A file shorter than the 16-byte header must not match and must not crash
        {
            const char shortData[] = "SQLite format";  // 13 bytes, no trailing NUL written
            remove("short.db3");
            std::ofstream shortDb;
            shortDb.open("short.db3", std::ios::trunc | std::ios::binary);
            shortDb.write(shortData, sizeof(shortData) - 1);
            shortDb.close();

            EXPECT_FALSE(SQLite::Database::isReadableWithoutKey("short.db3"));
            remove("short.db3");
        }

        // A 16-byte file with a garbage header does not match the magic string
        {
            const char garbage[16] = "garbage header";
            remove("garbage.db3");
            std::ofstream garbageDb;
            garbageDb.open("garbage.db3", std::ios::trunc | std::ios::binary);
            garbageDb.write(garbage, sizeof(garbage));
            garbageDb.close();

            EXPECT_FALSE(SQLite::Database::isReadableWithoutKey("garbage.db3"));
            remove("garbage.db3");
        }
    }
    remove("test.db3");
}

TEST(Database, isReadableWithoutKeyErrors)
{
    remove("unreadable.db3");
    {
        SQLite::Database db("unreadable.db3", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
        db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY)");

        // A lock is an operational error, not evidence of encryption.
        db.exec("BEGIN EXCLUSIVE");
        try
        {
            (void)SQLite::Database::isReadableWithoutKey("unreadable.db3");
            FAIL() << "Expected SQLITE_BUSY";
        }
        catch (const SQLite::Exception& e)
        {
            EXPECT_EQ(SQLITE_BUSY, e.getErrorCode());
        }
        db.exec("ROLLBACK");
    }

    // An invalid b-tree page is corrupt even with a valid file signature.
    {
        std::fstream file("unreadable.db3", std::ios::in | std::ios::out | std::ios::binary);
        ASSERT_TRUE(file.is_open());
        file.seekp(100, std::ios::beg);
        const char invalidPageType = 0;
        file.write(&invalidPageType, 1);
    }
    EXPECT_TRUE(SQLite::Database::hasSQLiteHeader("unreadable.db3"));
    {
        SQLite::Database db("unreadable.db3", SQLite::OPEN_READONLY);
        EXPECT_EQ(SQLITE_CORRUPT, db.tryExec("SELECT count(*) FROM sqlite_schema"));
    }
    EXPECT_FALSE(SQLite::Database::isReadableWithoutKey("unreadable.db3"));
    remove("unreadable.db3");

    // An unsupported SQLite schema format also makes the schema unreadable.
    {
        SQLite::Database db("unreadable.db3", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
        db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY)");
    }
    {
        std::fstream file("unreadable.db3", std::ios::in | std::ios::out | std::ios::binary);
        ASSERT_TRUE(file.is_open());
        file.seekp(47, std::ios::beg);
        const char unsupportedFormat = 15;
        file.write(&unsupportedFormat, 1);
    }
    EXPECT_FALSE(SQLite::Database::isReadableWithoutKey("unreadable.db3"));
    remove("unreadable.db3");
}

TEST(Database, keyAndRekeyValidateBufferArguments)
{
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    const unsigned char dummy = 0;
    const std::size_t tooLarge = static_cast<std::size_t>(INT_MAX) + 1;

    EXPECT_THROW(db.key(nullptr, 1), SQLite::Exception);
    EXPECT_THROW(db.rekey(nullptr, 1), SQLite::Exception);
    EXPECT_THROW(db.key(&dummy, tooLarge), SQLite::Exception);
    EXPECT_THROW(db.rekey(&dummy, tooLarge), SQLite::Exception);
}

#ifdef SQLITE_HAS_CODEC
TEST(Database, encryptAndDecrypt)
{
    remove("test.db3");
    {
        // Try to open the non-existing database
        EXPECT_THROW(SQLite::Database not_found("test.db3"), SQLite::Exception);
        EXPECT_THROW(SQLite::Database::isReadableWithoutKey("test.db3"), SQLite::Exception);
        EXPECT_THROW(SQLite::Database::isReadableWithoutKey(""), SQLite::Exception);

        // Create a new database
        SQLite::Database db("test.db3", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
        EXPECT_FALSE(db.tableExists("test"));
        db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, value TEXT)");
        EXPECT_TRUE(db.tableExists("test"));
    } // Close DB test.db3
    {
        // Reopen the database file and encrypt it
        EXPECT_TRUE(SQLite::Database::isReadableWithoutKey("test.db3"));
        SQLite::Database db("test.db3", SQLite::OPEN_READWRITE);
        // Encrypt the database
        db.rekey("123secret");
    } // Close DB test.db3
    {
        // Reopen the database file and try to use it
        EXPECT_FALSE(SQLite::Database::isReadableWithoutKey("test.db3"));
        SQLite::Database db("test.db3", SQLite::OPEN_READONLY);
        EXPECT_THROW(db.tableExists("test"), SQLite::Exception);
        db.key("123secret");
        EXPECT_TRUE(db.tableExists("test"));
    } // Close DB test.db3
    {
        // Reopen the database file and decrypt it
        EXPECT_FALSE(SQLite::Database::isReadableWithoutKey("test.db3"));
        SQLite::Database db("test.db3", SQLite::OPEN_READWRITE);
        // Decrypt the database
        db.key("123secret");
        db.rekey("");
    } // Close DB test.db3
    {
        // Reopen the database file and use it
        EXPECT_TRUE(SQLite::Database::isReadableWithoutKey("test.db3"));
        SQLite::Database db("test.db3", SQLite::OPEN_READWRITE);
        EXPECT_TRUE(db.tableExists("test"));
    } // Close DB test.db3
    remove("test.db3");
}

TEST(Database, encryptAndDecryptWithBinaryKey)
{
    const unsigned char key[] = { '1', '2', '3', 0, 's', 'e', 'c', 'r', 'e', 't' };
    remove("binary-key.db3");
    {
        SQLite::Database db("binary-key.db3", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
        db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, value TEXT)");
        db.rekey(key, sizeof(key));
    } // Close DB binary-key.db3
    {
        SQLite::Database db("binary-key.db3", SQLite::OPEN_READONLY);
        db.key(key, 3);
        EXPECT_THROW(db.tableExists("test"), SQLite::Exception);
    } // Close DB binary-key.db3
    {
        SQLite::Database db("binary-key.db3", SQLite::OPEN_READWRITE);
        db.key(key, sizeof(key));
        EXPECT_TRUE(db.tableExists("test"));
        db.rekey(nullptr, 0);
    } // Close DB binary-key.db3
    {
        EXPECT_TRUE(SQLite::Database::isReadableWithoutKey("binary-key.db3"));
        SQLite::Database db("binary-key.db3", SQLite::OPEN_READWRITE);
        EXPECT_TRUE(db.tableExists("test"));
    } // Close DB binary-key.db3
    remove("binary-key.db3");
}
#else // SQLITE_HAS_CODEC
TEST(Database, encryptAndDecrypt)
{
    remove("test.db3");
    {
        // Try to open the non-existing database
        EXPECT_THROW(SQLite::Database not_found("test.db3"), SQLite::Exception);
        EXPECT_THROW(SQLite::Database::isReadableWithoutKey("test.db3"), SQLite::Exception);
        EXPECT_THROW(SQLite::Database::isReadableWithoutKey(""), SQLite::Exception);

        // Create a new database
        SQLite::Database db("test.db3", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
        EXPECT_FALSE(db.tableExists("test"));
        db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, value TEXT)");
        EXPECT_TRUE(db.tableExists("test"));
    } // Close DB test.db3
    {
        // Reopen the database file and encrypt it
        EXPECT_TRUE(SQLite::Database::isReadableWithoutKey("test.db3"));
        SQLite::Database db("test.db3", SQLite::OPEN_READWRITE);
        // An empty key is a no-op even when built without encryption support
        EXPECT_NO_THROW(db.key(""));
        EXPECT_NO_THROW(db.key(nullptr, 0));
        // Encrypt the database
        EXPECT_THROW(db.key("123secret"), SQLite::Exception);
        EXPECT_THROW(db.rekey("123secret"), SQLite::Exception);
        const unsigned char key[] = { '1', '2', '3', 0, 's', 'e', 'c', 'r', 'e', 't' };
        EXPECT_THROW(db.key(key, sizeof(key)), SQLite::Exception);
        EXPECT_THROW(db.rekey(nullptr, 0), SQLite::Exception);
        EXPECT_THROW(db.rekey(key, sizeof(key)), SQLite::Exception);
    } // Close DB test.db3
    remove("test.db3");
}
#endif // SQLITE_HAS_CODEC
