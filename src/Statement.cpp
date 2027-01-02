/**
 * @file    Statement.cpp
 * @ingroup SQLiteCpp
 * @brief   A prepared SQLite Statement is a compiled SQL query ready to be executed, pointing to a row of result.
 *
 * Copyright (c) 2012-2027 Sebastien Rombauts (sebastien.rombauts@gmail.com)
 *
 * Distributed under the MIT License (MIT) (See accompanying file LICENSE.txt
 * or copy at http://opensource.org/licenses/MIT)
 */
#include <SQLiteCpp/Statement.h>

#include <SQLiteCpp/Database.h>
#include <SQLiteCpp/Column.h>
#include <SQLiteCpp/Exception.h>

#include "SqlString.h"

#include <sqlite3.h>
#include <climits>
#include <cstddef>
#include <cstring>
#include <memory>
#include <stdint.h>
#include <string>
#include <string_view>
#include <utility>

// check for if SQLite3 version >= 3.14.0
#if SQLITE_VERSION_NUMBER < 3014000
    #warning "SQLite3 version is less than 3.14.0, so expanded SQL is not available"
    #warning "To use expanded SQL, please upgrade to SQLite3 version 3.14.0 or later"
    #warning "If you want to disable this warning, define SQLITECPP_DISABLE_SQLITE3_EXPANDED_SQL"
    #warning "or use the specific project option in your build system"
    #warning "disabling expanded SQL support"
    #define SQLITECPP_DISABLE_SQLITE3_EXPANDED_SQL
#endif


namespace SQLite
{

static_assert(PREPARE_PERSISTENT == SQLITE_PREPARE_PERSISTENT, "SQLite::PREPARE_PERSISTENT must match SQLite");
static_assert(PREPARE_NO_VTAB == SQLITE_PREPARE_NO_VTAB, "SQLite::PREPARE_NO_VTAB must match SQLite");
#ifdef SQLITE_PREPARE_DONT_LOG
static_assert(PREPARE_DONT_LOG == SQLITE_PREPARE_DONT_LOG, "SQLite::PREPARE_DONT_LOG must match SQLite");
#endif

Statement::Statement(const Database& aDatabase, std::string aQuery, unsigned int aPrepFlags) :
    mQuery(std::move(aQuery)),
    mpSQLite(aDatabase.getHandle()),
    mpPreparedStatement(prepareStatement(aPrepFlags)) // prepare the SQL query (needs Database friendship)
{
    mColumnCount = sqlite3_column_count(mpPreparedStatement.get());
}

Statement::Statement(Statement&& aStatement) noexcept :
    mQuery(std::move(aStatement.mQuery)),
    mpSQLite(aStatement.mpSQLite),
    mpPreparedStatement(std::move(aStatement.mpPreparedStatement)),
    mColumnCount(aStatement.mColumnCount),
    mReprepareCount(aStatement.mReprepareCount),
    mbHasRow(aStatement.mbHasRow),
    mbDone(aStatement.mbDone),
    mColumnNames(std::move(aStatement.mColumnNames))
{
    aStatement.mpSQLite = nullptr;
    aStatement.mColumnCount = 0;
    aStatement.mReprepareCount = 0;
    aStatement.mbHasRow = false;
    aStatement.mbDone = false;
}

// Reset the statement to make it ready for a new execution (see also #clearBindings() below)
void Statement::reset()
{
    const int ret = tryReset();
    check(ret);
}

int Statement::tryReset() noexcept
{
    mbHasRow = false;
    mbDone = false;
    return sqlite3_reset(mpPreparedStatement.get());
}

// Clears away all the bindings of a prepared statement (can be associated with #reset() above).
void Statement::clearBindings()
{
    const int ret = sqlite3_clear_bindings(getPreparedStatement());
    check(ret);
}

int Statement::getIndex(const char * const apName) const
{
    return sqlite3_bind_parameter_index(getPreparedStatement(), apName);
}

// Bind an 32bits int value to a parameter "?", "?NNN", ":VVV", "@VVV" or "$VVV" in the SQL prepared statement
void Statement::bind(const int aIndex, const int32_t aValue)
{
    const int ret = sqlite3_bind_int(getPreparedStatement(), aIndex, aValue);
    check(ret);
}

// Bind a 32bits unsigned int value to a parameter "?", "?NNN", ":VVV", "@VVV" or "$VVV" in the SQL prepared statement
void Statement::bind(const int aIndex, const uint32_t aValue)
{
    const int ret = sqlite3_bind_int64(getPreparedStatement(), aIndex, aValue);
    check(ret);
}

// Bind a 64bits int value to a parameter "?", "?NNN", ":VVV", "@VVV" or "$VVV" in the SQL prepared statement
void Statement::bind(const int aIndex, const int64_t aValue)
{
    const int ret = sqlite3_bind_int64(getPreparedStatement(), aIndex, aValue);
    check(ret);
}

// Bind a double (64bits float) value to a parameter "?", "?NNN", ":VVV", "@VVV" or "$VVV" in the SQL prepared statement
void Statement::bind(const int aIndex, const double aValue)
{
    const int ret = sqlite3_bind_double(getPreparedStatement(), aIndex, aValue);
    check(ret);
}

// Bind a string_view value to a parameter "?", "?NNN", ":VVV", "@VVV" or "$VVV" in the SQL prepared statement
void Statement::bind(const int aIndex, const std::string_view aValue)
{
    const char* data = aValue.empty() ? "" : aValue.data();
    const int ret = sqlite3_bind_text64(getPreparedStatement(), aIndex, data,
                                        aValue.size(), SQLITE_TRANSIENT, SQLITE_UTF8);
    check(ret);
}

// Bind a text value to a parameter "?", "?NNN", ":VVV", "@VVV" or "$VVV" in the SQL prepared statement
void Statement::bind(const int aIndex, const char* apValue)
{
    const int ret = sqlite3_bind_text(getPreparedStatement(), aIndex, apValue, -1, SQLITE_TRANSIENT);
    check(ret);
}

// Bind a binary blob value to a parameter "?", "?NNN", ":VVV", "@VVV" or "$VVV" in the SQL prepared statement
void Statement::bind(const int aIndex, const void* apValue, const int aSize)
{
    // sqlite3_bind_blob() treats a null pointer as SQL NULL, even for size 0,
    // so substitute a valid pointer to bind a zero-length BLOB instead.
    const void* pData = (0 == aSize) ? static_cast<const void*>("") : apValue;
    const int ret = sqlite3_bind_blob(getPreparedStatement(), aIndex, pData, aSize, SQLITE_TRANSIENT);
    check(ret);
}

// Bind a binary blob using a 64-bit size and SQLITE_TRANSIENT
void Statement::bind64(const int aIndex, const void* apValue, const uint64_t aSize)
{
    const void* pData = (0 == aSize) ? static_cast<const void*>("") : apValue;
    const int ret = sqlite3_bind_blob64(getPreparedStatement(), aIndex, pData,
                                        static_cast<sqlite3_uint64>(aSize), SQLITE_TRANSIENT);
    check(ret);
}

// Bind a string value to a parameter "?", "?NNN", ":VVV", "@VVV" or "$VVV" in the SQL prepared statement
void Statement::bindNoCopy(const int aIndex, const std::string_view aValue)
{
    const char* data = aValue.empty() ? "" : aValue.data();
    const int ret = sqlite3_bind_text64(getPreparedStatement(), aIndex, data,
                                        aValue.size(), SQLITE_STATIC, SQLITE_UTF8);
    check(ret);
}

// Bind a text value to a parameter "?", "?NNN", ":VVV", "@VVV" or "$VVV" in the SQL prepared statement
void Statement::bindNoCopy(const int aIndex, const char* apValue)
{
    const int ret = sqlite3_bind_text(getPreparedStatement(), aIndex, apValue, -1, SQLITE_STATIC);
    check(ret);
}

// Bind a binary blob value to a parameter "?", "?NNN", ":VVV", "@VVV" or "$VVV" in the SQL prepared statement
void Statement::bindNoCopy(const int aIndex, const void* apValue, const int aSize)
{
    const void* pData = (0 == aSize) ? static_cast<const void*>("") : apValue;
    const int ret = sqlite3_bind_blob(getPreparedStatement(), aIndex, pData, aSize, SQLITE_STATIC);
    check(ret);
}

// Bind a binary blob using a 64-bit size and SQLITE_STATIC
void Statement::bindNoCopy64(const int aIndex, const void* apValue, const uint64_t aSize)
{
    const void* pData = (0 == aSize) ? static_cast<const void*>("") : apValue;
    const int ret = sqlite3_bind_blob64(getPreparedStatement(), aIndex, pData,
                                        static_cast<sqlite3_uint64>(aSize), SQLITE_STATIC);
    check(ret);
}

// Bind a NULL value to a parameter "?", "?NNN", ":VVV", "@VVV" or "$VVV" in the SQL prepared statement
void Statement::bind(const int aIndex)
{
    const int ret = sqlite3_bind_null(getPreparedStatement(), aIndex);
    check(ret);
}


// Execute a step of the query to fetch one row of results
bool Statement::executeStep()
{
    const int ret = tryExecuteStep();
    if ((SQLITE_ROW != ret) && (SQLITE_DONE != ret)) // on row or no (more) row ready, else it's a problem
    {
        if (ret == sqlite3_errcode(mpSQLite))
        {
            throw SQLite::Exception(mpSQLite, ret);
        }
        else
        {
            throw SQLite::Exception("Statement needs to be reseted", ret);
        }
    }

    return mbHasRow; // true only if one row is accessible by getColumn(N)
}

// Execute a one-step query with no expected result, and return the number of changes.
int Statement::exec()
{
    const int ret = tryExecuteStep();
    if (SQLITE_DONE != ret) // the statement has finished executing successfully
    {
        if (SQLITE_ROW == ret)
        {
            throw SQLite::Exception("exec() does not expect results. Use executeStep.");
        }
        else if (ret == sqlite3_errcode(mpSQLite))
        {
            throw SQLite::Exception(mpSQLite, ret);
        }
        else
        {
            throw SQLite::Exception("Statement needs to be reseted", ret);
        }
    }

    // Return the number of rows modified by those SQL statements (INSERT, UPDATE or DELETE)
    return sqlite3_changes(mpSQLite);
}

int Statement::tryExecuteStep() noexcept
{
    if (mbDone)
    {
        return SQLITE_MISUSE; // Statement needs to be reseted !
    }

    sqlite3_stmt* const pStmt = mpPreparedStatement.get();
    const int ret = sqlite3_step(pStmt);
    // sqlite3_step() may automatically reprepare the statement after a schema change.
    // sqlite3_stmt_status() requires a non-null statement (unlike sqlite3_step()).
    if (pStmt)
    {
        const int reprepareCount = sqlite3_stmt_status(pStmt, SQLITE_STMTSTATUS_REPREPARE, 0);
        if (reprepareCount != mReprepareCount)
        {
            mReprepareCount = reprepareCount;
            mColumnCount = sqlite3_column_count(pStmt);
            mColumnNames.clear();
        }
    }
    if (SQLITE_ROW == ret) // one row is ready : call getColumn(N) to access it
    {
        mbHasRow = true;
    }
    else
    {
        mbHasRow = false;
        mbDone = SQLITE_DONE == ret; // check if the query has finished executing
    }
    return ret;
}


// Return a copy of the column data specified by its index starting at 0
// (use the Column copy-constructor)
Column Statement::getColumn(const int aIndex) const
{
    checkRow();
    checkIndex(aIndex);

    // Share the Statement Object handle with the new Column created
    return Column(mpPreparedStatement, aIndex);
}

// Return a copy of the column data specified by its column name starting at 0
// (use the Column copy-constructor)
Column Statement::getColumn(const char* apName) const
{
    checkRow();
    const int index = getColumnIndex(apName);

    // Share the Statement Object handle with the new Column created
    return Column(mpPreparedStatement, index);
}

// Test if the column is NULL
bool Statement::isColumnNull(const int aIndex) const
{
    checkRow();
    checkIndex(aIndex);
    return (SQLITE_NULL == sqlite3_column_type(getPreparedStatement(), aIndex));
}

bool Statement::isColumnNull(const char* apName) const
{
    checkRow();
    const int index = getColumnIndex(apName);
    return (SQLITE_NULL == sqlite3_column_type(getPreparedStatement(), index));
}

// Return the named assigned to the specified result column (potentially aliased)
const char* Statement::getColumnName(const int aIndex) const
{
    checkIndex(aIndex);
    return sqlite3_column_name(getPreparedStatement(), aIndex);
}

#ifdef SQLITE_ENABLE_COLUMN_METADATA
// Return the named assigned to the specified result column (potentially aliased)
const char* Statement::getColumnOriginName(const int aIndex) const
{
    checkIndex(aIndex);
    return sqlite3_column_origin_name(getPreparedStatement(), aIndex);
}

// Return the original table name for the specified result column.
const char* Statement::getColumnTableName(const int aIndex) const
{
    checkIndex(aIndex);
    return sqlite3_column_table_name(getPreparedStatement(), aIndex);
}
#endif

// Return the index of the specified (potentially aliased) column name
int Statement::getColumnIndex(const char* apName) const
{
    // Build the map of column index by name on first call
    if (mColumnNames.empty())
    {
        for (int i = 0; i < mColumnCount; ++i)
        {
            const char* pName = sqlite3_column_name(getPreparedStatement(), i);
            if (pName)
            {
                mColumnNames[pName] = i;
            }
        }
    }

    const auto iIndex = mColumnNames.find(apName);
    if (iIndex == mColumnNames.end())
    {
        throw SQLite::Exception("Unknown column name.");
    }

    return iIndex->second;
}

const char* Statement::getColumnDeclaredType(const int aIndex) const
{
    checkIndex(aIndex);
    const char * result = sqlite3_column_decltype(getPreparedStatement(), aIndex);
    if (!result)
    {
        throw SQLite::Exception("Could not determine declared column type.");
    }
    else
    {
        return result;
    }
}

// Get number of rows modified by last INSERT, UPDATE or DELETE statement (not DROP table).
int Statement::getChanges() const noexcept
{
    return sqlite3_changes(mpSQLite);
}

int Statement::getBindParameterCount() const noexcept
{
    return sqlite3_bind_parameter_count(mpPreparedStatement.get());
}

// Return the numeric result code for the most recent failed API call (if any).
int Statement::getErrorCode() const noexcept
{
    return sqlite3_errcode(mpSQLite);
}

// Return the extended numeric result code for the most recent failed API call (if any).
int Statement::getExtendedErrorCode() const noexcept
{
    return sqlite3_extended_errcode(mpSQLite);
}

// Return UTF-8 encoded English language explanation of the most recent failed API call (if any).
const char* Statement::getErrorMsg() const noexcept
{
    return sqlite3_errmsg(mpSQLite);
}


// Return a UTF-8 string containing the SQL text of prepared statement with bound parameters expanded.
std::string Statement::getExpandedSQL() const
{
    #ifdef SQLITECPP_DISABLE_SQLITE3_EXPANDED_SQL
    throw SQLite::Exception("this version of SQLiteCpp does not support expanded SQL");
    #else
    const std::unique_ptr<char, decltype(&sqlite3_free)> expanded(sqlite3_expanded_sql(getPreparedStatement()),
                                                                &sqlite3_free);
    return expanded ? expanded.get() : "";
    #endif
}

Statement::RowIterator::RowIterator(Statement* apStatement): mpStatement(apStatement)
{}

Statement::RowIterator& Statement::RowIterator::operator++()
{
    if (!mpStatement->executeStep())
        mpStatement = nullptr;
    return *this;
}

void Statement::RowIterator::operator++(int)
{
    ++(*this);
}

bool Statement::RowIterator::operator==(const RowIterator& aOther) const
{
    return mpStatement == aOther.mpStatement;
}

bool Statement::RowIterator::operator!=(const RowIterator& aOther) const
{
    return !this->operator==(aOther);
}

Statement& Statement::RowIterator::operator*() const
{
    return *mpStatement;
}

Statement::RowIterator Statement::begin()
{
    reset();
    if (executeStep())
        return RowIterator { this };
    return RowIterator { nullptr };
}

Statement::RowIterator Statement::end()
{
    return RowIterator{ nullptr };
}


// Prepare SQLite statement object and return shared pointer to this object
Statement::TStatementPtr Statement::prepareStatement(unsigned int aPrepFlags)
{
    if (mQuery.size() >= static_cast<std::size_t>(INT_MAX))
    {
        throw SQLite::Exception("SQL string is too long.", SQLITE_TOOBIG);
    }
    const char* pQuery = SqlString::checkedCString(mQuery);
    const int queryLength = static_cast<int>(mQuery.size());
    // Include the known terminator to avoid SQLite copying the SQL before parsing.
    // For oversized SQL, omit it so SQLite rejects the whole input before parsing any prefix.
    const int prepareLength = queryLength <= sqlite3_limit(mpSQLite, SQLITE_LIMIT_SQL_LENGTH, -1) ?
                              queryLength + 1 : queryLength;
    sqlite3_stmt* statement;
    const char* pTail = nullptr;
    const int ret = sqlite3_prepare_v3(mpSQLite, pQuery, prepareLength, aPrepFlags, &statement, &pTail);
    if (SQLITE_OK != ret)
    {
        throw SQLite::Exception(mpSQLite, ret);
    }
    TStatementPtr prepared(statement, sqlite3_finalize);
    if (pTail && pTail[std::strspn(pTail, " \t\n\r\f\v")] != '\0')
    {
        throw SQLite::Exception("Unexpected text after the first SQL statement.");
    }
    return prepared;
}

// Return prepered statement object or throw
sqlite3_stmt* Statement::getPreparedStatement() const
{
    sqlite3_stmt* ret = mpPreparedStatement.get();
    if (ret)
    {
        return ret;
    }
    throw SQLite::Exception("Statement was not prepared.");
}

}  // namespace SQLite
