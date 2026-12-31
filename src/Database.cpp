/**
 * @file    Database.cpp
 * @ingroup SQLiteCpp
 * @brief   Management of a SQLite Database Connection.
 *
 * Copyright (c) 2012-2026 Sebastien Rombauts (sebastien.rombauts@gmail.com)
 *
 * Distributed under the MIT License (MIT) (See accompanying file LICENSE.txt
 * or copy at http://opensource.org/licenses/MIT)
 */
#include <SQLiteCpp/Database.h>

#include <SQLiteCpp/Assertion.h>
#include <SQLiteCpp/Backup.h>
#include <SQLiteCpp/Column.h>
#include <SQLiteCpp/Exception.h>
#include <SQLiteCpp/Statement.h>

#include "SqlString.h"

#include <sqlite3.h>

#if SQLITE_VERSION_NUMBER < 3038000
    #error "SQLiteCpp 4.0 requires SQLite 3.38.0 or newer"
#endif
#include <climits>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string.h>
#include <utility>

#ifdef _WIN32
#include <cstdio>
#include <memory>
#include <share.h>
#include <windows.h>
#else
#include <fstream>
#include <ios>
#endif

#ifndef SQLITE_DETERMINISTIC
#define SQLITE_DETERMINISTIC 0x800
#endif // SQLITE_DETERMINISTIC

namespace SQLite
{

const int   OK                = SQLITE_OK;
const int   OPEN_READONLY     = SQLITE_OPEN_READONLY;
const int   OPEN_READWRITE    = SQLITE_OPEN_READWRITE;
const int   OPEN_CREATE       = SQLITE_OPEN_CREATE;
const int   OPEN_URI          = SQLITE_OPEN_URI;
const int   OPEN_MEMORY       = SQLITE_OPEN_MEMORY;
const int   OPEN_NOMUTEX      = SQLITE_OPEN_NOMUTEX;
const int   OPEN_FULLMUTEX    = SQLITE_OPEN_FULLMUTEX;
const int   OPEN_SHAREDCACHE  = SQLITE_OPEN_SHAREDCACHE;
const int   OPEN_PRIVATECACHE = SQLITE_OPEN_PRIVATECACHE;
// check if sqlite version is >= 3.31.0 and SQLITE_OPEN_NOFOLLOW is defined
#if SQLITE_VERSION_NUMBER >= 3031000 && defined(SQLITE_OPEN_NOFOLLOW)
const int   OPEN_NOFOLLOW     = SQLITE_OPEN_NOFOLLOW;
#else
const int   OPEN_NOFOLLOW     = 0;
#endif

const char* const VERSION        = SQLITE_VERSION;
const int         VERSION_NUMBER = SQLITE_VERSION_NUMBER;

// Return SQLite version string using runtime call to the compiled library
const char* getLibVersion() noexcept
{
    return sqlite3_libversion();
}

// Return SQLite version number using runtime call to the compiled library
int getLibVersionNumber() noexcept
{
    return sqlite3_libversion_number();
}


// Open the provided database UTF-8 filename with SQLite::OPEN_xxx provided flags.
Database::Database(const char* apFilename,
                   const int   aFlags         /* = SQLite::OPEN_READONLY*/,
                   const int   aBusyTimeoutMs /* = 0 */,
                   const char* apVfs          /* = nullptr*/) :
    mFilename(apFilename ? apFilename : "")
{
    sqlite3* handle;
    const int ret = sqlite3_open_v2(apFilename, &handle, aFlags, apVfs);
    mSQLitePtr.reset(handle);
    if (SQLITE_OK != ret)
    {
        throw SQLite::Exception(handle, ret);
    }
    if (aBusyTimeoutMs > 0)
    {
        setBusyTimeout(aBusyTimeoutMs);
    }
}

// Deleter functor to use with smart pointers to close the SQLite database connection in an RAII fashion.
void Database::Deleter::operator()(sqlite3* apSQLite)
{
    const int ret = sqlite3_close(apSQLite); // Calling sqlite3_close() with a nullptr argument is a harmless no-op.

    // Avoid unreferenced variable warning when build in release mode
    (void) ret;

    // Only case of error is SQLITE_BUSY: "database is locked" (some statements are not finalized)
    // Never throw an exception in a destructor :
    SQLITECPP_ASSERT(SQLITE_OK == ret, "database is locked");  // See SQLITECPP_ENABLE_ASSERT_HANDLER
}

// Set a busy handler that sleeps for a specified amount of time when a table is locked.
void Database::setBusyTimeout(const int aBusyTimeoutMs)
{
    const int ret = sqlite3_busy_timeout(getHandle(), aBusyTimeoutMs);
    check(ret);
}

// Shortcut to execute one or multiple SQL statements without results (UPDATE, INSERT, ALTER, COMMIT, CREATE...).
// Return the number of changes.
int Database::exec(const char* apQueries)
{
    const int ret = tryExec(apQueries);
    check(ret);

    // Return the number of rows modified by those SQL statements (INSERT, UPDATE or DELETE only)
    return sqlite3_changes(getHandle());
}

int Database::exec(const std::string& aQueries)
{
    return exec(SqlString::checkedCString(aQueries));
}

int Database::tryExec(const char* apQueries) noexcept
{
    return sqlite3_exec(getHandle(), apQueries, nullptr, nullptr, nullptr);
}

int Database::tryExec(const std::string& aQueries) noexcept
{
    if (SqlString::containsNul(aQueries))
    {
        return SQLITE_MISUSE;
    }
    return tryExec(aQueries.c_str());
}

// Shortcut to execute a one step query and fetch the first column of the result.
// WARNING: Be very careful with this dangerous method: you have to
// make a COPY OF THE result, else it will be destroy before the next line
// (when the underlying temporary Statement and Column objects are destroyed)
// this is an issue only for pointer type result (ie. char* and blob)
// (use the Column copy-constructor)
Column Database::execAndGet(std::string aQuery)
{
    Statement query(*this, std::move(aQuery));
    (void)query.executeStep(); // Can return false if no result, which will throw next line in getColumn()
    return query.getColumn(0);
}

// Shortcut to test if a table exists.
bool Database::tableExists(const char* apTableName) const
{
    Statement query(*this, "SELECT count(*) FROM sqlite_master WHERE type='table' AND name=?");
    query.bind(1, apTableName);
    (void)query.executeStep(); // Cannot return false, as the above query always return a result
    return (1 == query.getColumn(0).getInt());
}

// Get the rowid of the most recent successful INSERT into the database from the current connection.
std::int64_t Database::getLastInsertRowid() const noexcept
{
    return sqlite3_last_insert_rowid(getHandle());
}

// Get number of rows modified by last INSERT, UPDATE or DELETE statement (not DROP table).
int Database::getChanges() const noexcept
{
    return sqlite3_changes(getHandle());
}

// Get total number of rows modified by all INSERT, UPDATE or DELETE statement since connection.
int Database::getTotalChanges() const noexcept
{
    return sqlite3_total_changes(getHandle());
}

// Return the numeric result code for the most recent failed API call (if any).
int Database::getErrorCode() const noexcept
{
    return sqlite3_errcode(getHandle());
}

// Return the extended numeric result code for the most recent failed API call (if any).
int Database::getExtendedErrorCode() const noexcept
{
    return sqlite3_extended_errcode(getHandle());
}

// Return UTF-8 encoded English language explanation of the most recent failed API call (if any).
const char* Database::getErrorMsg() const noexcept
{
    return sqlite3_errmsg(getHandle());
}

// Attach a custom function to your sqlite database. Assumes UTF8 text representation.
// Parameter details can be found here: http://www.sqlite.org/c3ref/create_function.html
void Database::createFunction(const char*   apFuncName,
                              int           aNbArg,
                              bool          abDeterministic,
                              void*         apApp,
                              void        (*apFunc)(sqlite3_context *, int, sqlite3_value **),
                              void        (*apStep)(sqlite3_context *, int, sqlite3_value **) /* = nullptr */,
                              void        (*apFinal)(sqlite3_context *) /* = nullptr */, // NOLINT(readability/casting)
                              void        (*apDestroy)(void *) /* = nullptr */)
{
    int textRep = SQLITE_UTF8;
    // optimization if deterministic function (e.g. of nondeterministic function random())
    if (abDeterministic)
    {
        textRep = textRep | SQLITE_DETERMINISTIC;
    }
    const int ret = sqlite3_create_function_v2(getHandle(), apFuncName, aNbArg, textRep,
                                               apApp, apFunc, apStep, apFinal, apDestroy);
    check(ret);
}

// Load an extension into the sqlite database. Only affects the current connection.
// Parameter details can be found here: http://www.sqlite.org/c3ref/load_extension.html
void Database::loadExtension(const char* apExtensionName, const char *apEntryPointName)
{
#ifdef SQLITE_OMIT_LOAD_EXTENSION
    // Unused
    (void)apExtensionName;
    (void)apEntryPointName;

    throw SQLite::Exception("sqlite extensions are disabled");
#else
#ifdef SQLITE_DBCONFIG_ENABLE_LOAD_EXTENSION // Since SQLite 3.13 (2016-05-18):
    // Security warning:
    // It is recommended that the SQLITE_DBCONFIG_ENABLE_LOAD_EXTENSION method be used to enable only this interface.
    // The use of the sqlite3_enable_load_extension() interface should be avoided to keep the SQL load_extension()
    // disabled and prevent SQL injections from giving attackers access to extension loading capabilities.
    // sqlite3_db_config is variadic; pass a typed null pointer for its optional int* output.
    int ret = sqlite3_db_config(getHandle(), SQLITE_DBCONFIG_ENABLE_LOAD_EXTENSION, 1, static_cast<int*>(nullptr));
#else
    int ret = sqlite3_enable_load_extension(getHandle(), 1);
#endif
    check(ret);

    ret = sqlite3_load_extension(getHandle(), apExtensionName, apEntryPointName, 0);
    check(ret);
#endif
}

// Set the key for the current sqlite database instance.
void Database::key(const std::string& aKey) const
{
    key(aKey.data(), aKey.size());
}

// Set the key for the current sqlite database instance from a binary buffer.
void Database::key(const void* apKey, const std::size_t aSize) const
{
    if ((nullptr == apKey) && (aSize > 0))
    {
        throw SQLite::Exception("Encryption key buffer must not be null when its size is positive.");
    }
    if (aSize > static_cast<std::size_t>(INT_MAX))
    {
        throw SQLite::Exception("Encryption key is too large.");
    }

    const int passLen = static_cast<int>(aSize);
#ifdef SQLITE_HAS_CODEC
    if (passLen > 0)
    {
        const int ret = sqlite3_key(getHandle(), apKey, passLen);
        check(ret);
    }
#else // SQLITE_HAS_CODEC
    static_cast<void>(apKey); // silence unused parameter warning
    if (passLen > 0)
    {
        throw SQLite::Exception("No encryption support, recompile with SQLITE_HAS_CODEC to enable.");
    }
#endif // SQLITE_HAS_CODEC
}

// Reset the key for the current sqlite database instance.
void Database::rekey(const std::string& aNewKey) const
{
    return rekey(aNewKey.data(), aNewKey.size()); // LCOV_EXCL_LINE
}

// Reset the key for the current sqlite database instance from a binary buffer.
void Database::rekey(const void* apNewKey, const std::size_t aSize) const
{
    if ((nullptr == apNewKey) && (aSize > 0))
    {
        throw SQLite::Exception("Encryption key buffer must not be null when its size is positive.");
    }
    if (aSize > static_cast<std::size_t>(INT_MAX))
    {
        throw SQLite::Exception("Encryption key is too large.");
    }

    const int passLen = static_cast<int>(aSize);
#ifdef SQLITE_HAS_CODEC
    if (passLen > 0)
    {
        const int ret = sqlite3_rekey(getHandle(), apNewKey, passLen);
        check(ret);
    }
    else
    {
        const int ret = sqlite3_rekey(getHandle(), nullptr, 0);
        check(ret);
    }
#else // SQLITE_HAS_CODEC
    static_cast<void>(apNewKey); // silence unused parameter warning
    static_cast<void>(passLen); // silence unused parameter warning
    throw SQLite::Exception("No encryption support, recompile with SQLITE_HAS_CODEC to enable.");
#endif // SQLITE_HAS_CODEC
}

namespace
{
#ifdef _WIN32
struct HeaderFileCloser
{
    void operator()(std::FILE* apFile) const noexcept
    {
        std::fclose(apFile);
    }
};
using HeaderFile = std::unique_ptr<std::FILE, HeaderFileCloser>;

HeaderFile openHeaderFile(const std::string& aFilename)
{
    // SQLite takes UTF-8 filenames, while narrow Windows CRT paths use the ANSI code page.
    const int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, aFilename.c_str(), -1, nullptr, 0);
    if (size <= 1)
    {
        return {};
    }

    std::wstring wideFilename(static_cast<std::size_t>(size), L'\0');
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, aFilename.c_str(), -1, wideFilename.data(), size) == 0)
    {
        return {};
    }

    // The database may already be open for reading and writing by SQLite.
    return HeaderFile(_wfsopen(wideFilename.c_str(), L"rb", _SH_DENYNO));
}
#endif

// Return the bytes read, or std::nullopt if the file could not be opened.
std::optional<std::size_t> readFileHeader(const std::string& aFilename, char* apBuffer, std::size_t aSize)
{
#ifdef _WIN32
    const auto file = openHeaderFile(aFilename);
    if (!file)
    {
        return std::nullopt;
    }
    return std::fread(apBuffer, 1, aSize, file.get());
#else
    // Keep the stream's large-file support on 32-bit platforms.
    std::ifstream file(aFilename.c_str(), std::ios::in | std::ios::binary);
    if (!file.is_open())
    {
        return std::nullopt;
    }
    file.seekg(0, std::ios::beg);
    file.read(apBuffer, static_cast<std::streamsize>(aSize));
    return static_cast<std::size_t>(file.gcount());
#endif
}
}  // namespace

// Test whether a file starts with the standard SQLite format signature.
bool Database::hasSQLiteHeader(const std::string& aFilename)
{
    if (aFilename.empty())
    {
        throw SQLite::Exception("Could not open database, the aFilename parameter was empty.");
    }

    char header[16] = {};
    const auto bytesRead = readFileHeader(aFilename, header, sizeof(header));
    if (!bytesRead)
    {
        throw SQLite::Exception("Error opening file: " + aFilename);
    }
    if (*bytesRead != sizeof(header))
    {
        return false;
    }

    return memcmp(header, "SQLite format 3\000", 16) == 0;
}

// Test whether SQLite can read the database schema without a key.
bool Database::isReadableWithoutKey(const std::string& aFilename)
{
    if (aFilename.empty())
    {
        throw SQLite::Exception("Could not open database, the aFilename parameter was empty.");
    }

    Database db(aFilename, SQLite::OPEN_READONLY);
    const int ret = db.tryExec("SELECT count(*) FROM sqlite_schema");

    if (SQLITE_OK == ret)
    {
        return true;
    }

    switch (ret & 0xff)
    {
    case SQLITE_NOTADB:
    case SQLITE_CORRUPT:
    case SQLITE_ERROR:
        return false;

    default:
        throw SQLite::Exception(db.getHandle(), ret);
    }
}

// Parse header data from a database.
Header Database::getHeaderInfo(const std::string& aFilename)
{
    Header h;
    unsigned char buf[100];
    char* pHeaderStr = reinterpret_cast<char*>(&h.headerStr[0]);

    if (aFilename.empty())
    {
        throw SQLite::Exception("Filename parameter is empty");
    }

    const auto bytesRead = readFileHeader(aFilename, reinterpret_cast<char*>(buf), sizeof(buf));
    if (!bytesRead)
    {
        throw SQLite::Exception("Error opening file " + aFilename);
    }
    if (*bytesRead != sizeof(buf))
    {
        throw SQLite::Exception("File " + aFilename + " is too short");
    }

    // If the "magic string" can't be found then header is invalid, corrupt or unreadable
    memcpy(pHeaderStr, buf, sizeof(h.headerStr));
    pHeaderStr[15] = '\0';
    if (strncmp(pHeaderStr, "SQLite format 3", 15) != 0)
    {
        throw SQLite::Exception("Invalid or encrypted SQLite header in file " + aFilename);
    }

    const auto readBE32 = [&buf](std::size_t offset) -> std::uint32_t
    {
        return (static_cast<std::uint32_t>(buf[offset])     << 24) |
               (static_cast<std::uint32_t>(buf[offset + 1]) << 16) |
               (static_cast<std::uint32_t>(buf[offset + 2]) <<  8) |
               (static_cast<std::uint32_t>(buf[offset + 3]) <<  0);
    };

    h.pageSizeBytes = (static_cast<std::uint32_t>(buf[16]) << 8) | static_cast<std::uint32_t>(buf[17]);
    if (h.pageSizeBytes == 1)
    {
        h.pageSizeBytes = 65536;
    }
    h.fileFormatWriteVersion = buf[18];
    h.fileFormatReadVersion = buf[19];
    h.reservedSpaceBytes = buf[20];
    h.maxEmbeddedPayloadFrac = buf[21];
    h.minEmbeddedPayloadFrac = buf[22];
    h.leafPayloadFrac = buf[23];
    h.fileChangeCounter = readBE32(24);
    h.databaseSizePages = readBE32(28);
    h.firstFreelistTrunkPage = readBE32(32);
    h.totalFreelistPages = readBE32(36);
    h.schemaCookie = readBE32(40);
    h.schemaFormatNumber = readBE32(44);
    h.defaultPageCacheSizeBytes = readBE32(48);
    h.largestBTreePageNumber = readBE32(52);
    h.databaseTextEncoding = readBE32(56);
    h.userVersion = readBE32(60);
    h.incrementalVaccumMode = readBE32(64);
    h.applicationId = readBE32(68);
    h.versionValidFor = readBE32(92);
    h.sqliteVersion = readBE32(96);

    return h;
}

void Database::backup(const char* apFilename, BackupType aType)
{
    // Open the database file identified by apFilename
    const int otherFlags = (aType == BackupType::Save) ? (SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE)
                                                       : SQLite::OPEN_READWRITE;
    Database otherDatabase(apFilename, otherFlags);

    // For a 'Save' operation, data is copied from the current Database to the other. A 'Load' is the reverse.
    Database& src = (aType == BackupType::Save ? *this : otherDatabase);
    Database& dest = (aType == BackupType::Save ? otherDatabase : *this);

    // Set up the backup procedure to copy between the "main" databases of each connection
    Backup bkp(dest, src);
    bkp.executeStep(); // Execute all steps at once

    // RAII Finish Backup an Close the other Database
}

}  // namespace SQLite
