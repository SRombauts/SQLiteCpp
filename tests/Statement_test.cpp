/**
 * @file    Statement_test.cpp
 * @ingroup tests
 * @brief   Test of a SQLiteCpp Statement.
 *
 * Copyright (c) 2012-2027 Sebastien Rombauts (sebastien.rombauts@gmail.com)
 *
 * Distributed under the MIT License (MIT) (See accompanying file LICENSE.txt
 * or copy at http://opensource.org/licenses/MIT)
 */

#include <SQLiteCpp/Database.h>
#include <SQLiteCpp/Column.h>
#include <SQLiteCpp/Exception.h>
#include <SQLiteCpp/Statement.h>

#include <cstddef>     // for std::nullptr_t
#include <initializer_list>
#include <iterator>    // for std::iterator_traits, std::input_iterator_tag
#include <string>
#include <string_view>
#include <type_traits> // for std::is_same, std::void_t
#include <utility>     // for std::declval, std::move
#include <sqlite3.h>   // for SQLITE_DONE

#include <gtest/gtest.h>

#include <stdint.h>
#include <string.h>

#include <climits> // For INT_MAX

TEST(Statement, invalid)
{
    // Create a new database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE|SQLite::OPEN_CREATE);
    EXPECT_EQ(SQLite::OK, db.getErrorCode());
    EXPECT_EQ(SQLite::OK, db.getExtendedErrorCode());

    // Compile a SQL query, but without any table in the database
    EXPECT_THROW(SQLite::Statement query(db, "SELECT * FROM test"), SQLite::Exception);
    EXPECT_EQ(SQLITE_ERROR, db.getErrorCode());
    EXPECT_EQ(SQLITE_ERROR, db.getExtendedErrorCode());

    EXPECT_EQ(0, db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, value TEXT)"));
    EXPECT_EQ(SQLite::OK, db.getErrorCode());
    EXPECT_EQ(SQLite::OK, db.getExtendedErrorCode());

    // Compile a SQL query with no parameter
    SQLite::Statement query(db, "SELECT * FROM test");
    EXPECT_STREQ("SELECT * FROM test", query.getQuery().c_str());
    EXPECT_EQ(2, query.getColumnCount ());
    EXPECT_FALSE(query.hasRow());
    EXPECT_FALSE(query.isDone());
    EXPECT_EQ(SQLite::OK, query.getErrorCode());
    EXPECT_EQ(SQLite::OK, query.getExtendedErrorCode());
    EXPECT_THROW(query.isColumnNull(-1), SQLite::Exception);
    EXPECT_THROW(query.isColumnNull(0), SQLite::Exception);
    EXPECT_THROW(query.isColumnNull(1), SQLite::Exception);
    EXPECT_THROW(query.isColumnNull(2), SQLite::Exception);
    EXPECT_THROW(query.getColumn(-1), SQLite::Exception);
    EXPECT_THROW(query.getColumn(0), SQLite::Exception);
    EXPECT_THROW(query.getColumn(1), SQLite::Exception);
    EXPECT_THROW(query.getColumn(2), SQLite::Exception);

    query.reset();
    EXPECT_FALSE(query.hasRow());
    EXPECT_FALSE(query.isDone());

    query.executeStep();
    EXPECT_FALSE(query.hasRow());
    EXPECT_TRUE( query.isDone());
    query.reset();
    EXPECT_FALSE(query.hasRow());
    EXPECT_FALSE(query.isDone());

    query.reset();
    EXPECT_THROW(query.bind(-1, 123), SQLite::Exception);
    EXPECT_THROW(query.bind(0, 123), SQLite::Exception);
    EXPECT_THROW(query.bind(1, 123), SQLite::Exception);
    EXPECT_THROW(query.bind(2, 123), SQLite::Exception);
    EXPECT_THROW(query.bind(0, "abc"), SQLite::Exception);
    EXPECT_THROW(query.bind(0), SQLite::Exception);
    EXPECT_EQ(SQLITE_RANGE, db.getErrorCode());
    EXPECT_EQ(SQLITE_RANGE, db.getExtendedErrorCode());
    EXPECT_STREQ("column index out of range", db.getErrorMsg());
    EXPECT_EQ(SQLITE_RANGE, query.getErrorCode());
    EXPECT_EQ(SQLITE_RANGE, query.getExtendedErrorCode());
    EXPECT_STREQ("column index out of range", query.getErrorMsg());

    query.exec(); // exec() instead of executeStep() as there is no result
    EXPECT_THROW(query.isColumnNull(0), SQLite::Exception);
    EXPECT_THROW(query.getColumn(0), SQLite::Exception);

    EXPECT_THROW(query.exec(), SQLite::Exception); // exec() shall throw as it needs to be reseted

    // Add a first row
    EXPECT_EQ(1, db.exec("INSERT INTO test VALUES (NULL, 'first')"));
    EXPECT_EQ(1, db.getLastInsertRowid());
    EXPECT_EQ(1, db.getTotalChanges());

    query.reset();
    EXPECT_FALSE(query.hasRow());
    EXPECT_FALSE(query.isDone());

    EXPECT_THROW(query.exec(), SQLite::Exception); // exec() shall throw as it does not expect a result
}

TEST(Statement, prepareFlags)
{
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    SQLite::Statement query(db, "SELECT ?", SQLite::PREPARE_PERSISTENT | SQLite::PREPARE_NO_VTAB);
    query.bind(1, 42);
    ASSERT_TRUE(query.executeStep());
    EXPECT_EQ(42, query.getColumn(0).getInt());

    // A table-valued PRAGMA is a virtual table, independently of optional SQLite extensions.
    const std::string sql = "SELECT * FROM pragma_table_info('sqlite_master')";
    EXPECT_NE(0, SQLite::Statement(db, sql).getColumnCount());
    EXPECT_THROW(SQLite::Statement(db, sql, SQLite::PREPARE_NO_VTAB), SQLite::Exception);
    EXPECT_THROW(SQLite::Statement(db, "invalid SQL", SQLite::PREPARE_DONT_LOG), SQLite::Exception);
}

TEST(Statement, ownedQuery)
{
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    const std::string sql = "SELECT 123456789; \t\n";
    std::string input = sql;
    SQLite::Statement copied(db, input);
    input.clear();
    EXPECT_EQ(sql, copied.getQuery());

    input = sql;
    SQLite::Statement moved(db, std::move(input));
    EXPECT_EQ(sql, moved.getQuery());
    ASSERT_TRUE(moved.executeStep());
    EXPECT_EQ(123456789, moved.getColumn(0).getInt());

    // Retain the supplied text even when SQLite does not produce a prepared statement.
    for (const char* text : {"", "  ", "-- comment", "/* comment */"})
    {
        const SQLite::Statement query(db, text);
        EXPECT_EQ(text, query.getQuery());
    }

    // A non-terminated slice can be explicitly materialized as an owning string.
    const std::string padded = sql + "not part of the query";
    const std::string_view slice(padded.data(), sql.size());
    SQLite::Statement bounded(db, std::string(slice));
    EXPECT_EQ(sql, bounded.getQuery());
    EXPECT_EQ(123456789, db.execAndGet(std::string(slice)).getInt());
}

TEST(Statement, enforceSqlLengthLimit)
{
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    db.exec("PRAGMA foreign_keys=OFF");
    const int originalLimit = sqlite3_limit(db.getHandle(), SQLITE_LIMIT_SQL_LENGTH, 100);

    // A SQL string exactly at the limit is valid, including trailing whitespace.
    std::string sql = "SELECT 1;";
    sql.resize(100, ' ');
    EXPECT_EQ(1, db.execAndGet(sql).getInt());

    // A terminator passed to prepare_v3 would otherwise allow SQLite to accept a short
    // statement followed by enough whitespace to exceed the limit.
    sql = "PRAGMA foreign_keys=ON;";
    sql.resize(101, ' ');
    EXPECT_THROW(SQLite::Statement query(db, sql), SQLite::Exception);
    EXPECT_EQ(SQLITE_TOOBIG, db.getErrorCode());
    EXPECT_EQ(nullptr, sqlite3_next_stmt(db.getHandle(), nullptr));

    sqlite3_limit(db.getHandle(), SQLITE_LIMIT_SQL_LENGTH, originalLimit);
    EXPECT_EQ(0, db.execAndGet("PRAGMA foreign_keys").getInt());
}

TEST(Statement, rejectTrailingSql)
{
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    db.exec("CREATE TABLE test (id INTEGER); INSERT INTO test VALUES (1)");

    EXPECT_THROW(SQLite::Statement query(db, "DELETE FROM test WHERE id=?; DELETE FROM test WHERE id=?"),
                 SQLite::Exception);
    EXPECT_THROW(SQLite::Statement query(db, "DELETE FROM test; invalid SQL"), SQLite::Exception);
    EXPECT_THROW(SQLite::Statement query(db, "SELECT 1; -- comment"), SQLite::Exception);
    EXPECT_THROW(SQLite::Statement query(db, "SELECT 1; /* comment */"), SQLite::Exception);
    EXPECT_THROW(SQLite::Statement query(db, "SELECT 1;;"), SQLite::Exception);
    EXPECT_THROW(SQLite::Statement query(db, "SELECT 1;\xEF\xBB\xBF"), SQLite::Exception);
    EXPECT_THROW(db.execAndGet("SELECT 1; SELECT 2"), SQLite::Exception);
    db.exec("PRAGMA foreign_keys=OFF");
    EXPECT_THROW(SQLite::Statement query(db, "SELECT 1; PRAGMA foreign_keys=ON"), SQLite::Exception);
    EXPECT_EQ(nullptr, sqlite3_next_stmt(db.getHandle(), nullptr));
    EXPECT_EQ(0, db.execAndGet("PRAGMA foreign_keys").getInt());
    EXPECT_EQ(1, db.execAndGet("SELECT count(*) FROM test").getInt());
}

TEST(Statement, rejectEmbeddedNulInSql)
{
    using namespace std::string_literals;
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    const auto queries = {
        "\0SELECT 1;"s,
        "SELECT 1;\0SELECT 2;"s,
        "SELECT 1;\0"s,
        "\0"s,
    };
    for (const auto& query : queries)
    {
        EXPECT_THROW(SQLite::Statement statement(db, query), SQLite::Exception);
        EXPECT_EQ(nullptr, sqlite3_next_stmt(db.getHandle(), nullptr));
    }

    // Some PRAGMAs take effect while preparing the statement, not while executing it.
    db.exec("PRAGMA foreign_keys=OFF");
    EXPECT_THROW(SQLite::Statement statement(db, "PRAGMA foreign_keys=ON;\0SELECT 1;"s), SQLite::Exception);
    EXPECT_EQ(0, db.execAndGet("PRAGMA foreign_keys").getInt());

    SQLite::Statement statement(db, "SELECT 1;\0SELECT 2;");
    EXPECT_EQ("SELECT 1;", statement.getQuery());
    ASSERT_TRUE(statement.executeStep());
    EXPECT_EQ(1, statement.getColumn(0).getInt());
}

TEST(Statement, allowEmbeddedNulInBoundValues)
{
    using namespace std::string_literals;
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    SQLite::Statement statement(db, "SELECT ?1, hex(?2), typeof(?2)"s);
    const auto value = "a\0b"s;
    statement.bind(1, value);
    statement.bind(2, value.data(), static_cast<int>(value.size()));
    ASSERT_TRUE(statement.executeStep());
    EXPECT_TRUE(statement.getColumn(0).isText());
    EXPECT_EQ(value, statement.getColumn(0).getString());
    EXPECT_EQ("610062", statement.getColumn(1).getString());
    EXPECT_EQ("blob", statement.getColumn(2).getString());
}

TEST(Statement, allowSingleStatementWithSemicolons)
{
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    EXPECT_EQ(1, db.execAndGet("SELECT 1; \t\r\n\f\v").getInt());
    SQLite::Statement query(db, "SELECT ';' /* comment */;");
    ASSERT_TRUE(query.executeStep());
    EXPECT_EQ(";", query.getColumn(0).getString());

    db.exec("CREATE TABLE test (id INTEGER)");
    SQLite::Statement trigger(db, "CREATE TRIGGER cleanup AFTER INSERT ON test BEGIN "
                                  "DELETE FROM test WHERE id=0; DELETE FROM test WHERE id=1; END;");
    trigger.exec();
}

SQLite::Statement StatementBuilder(SQLite::Database& aDb, const char* apQuery)
{
    return SQLite::Statement(aDb, apQuery);
}

TEST(Statement, moveConstructor)
{
    // Create a new database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    EXPECT_EQ(0, db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, value TEXT)"));
    EXPECT_EQ(1, db.exec("INSERT INTO test VALUES (NULL, 'first')"));
    EXPECT_EQ(1, db.getLastInsertRowid());

    SQLite::Statement query = StatementBuilder(db, "SELECT * FROM test");
    EXPECT_FALSE(query.getQuery().empty());
    EXPECT_FALSE(query.hasRow());
    EXPECT_FALSE(query.isDone());
    EXPECT_EQ(2, query.getColumnCount());
    SQLite::Statement moved = std::move(query);
    EXPECT_TRUE(query.getQuery().empty());
    EXPECT_FALSE(moved.getQuery().empty());
    EXPECT_EQ(2, moved.getColumnCount());
    // Execute
    moved.executeStep();
    EXPECT_TRUE(moved.hasRow());
    EXPECT_FALSE(moved.isDone());
    EXPECT_FALSE(query.hasRow());
    EXPECT_FALSE(query.isDone());

    // Const statement lookup
    const auto const_query = std::move(moved);
    auto index = const_query.getColumnIndex("value");
    EXPECT_EQ(1, index);
    EXPECT_NO_THROW(const_query.getColumn(index));

    // Moved statements should throw
    EXPECT_THROW(query.getColumnIndex("value"), SQLite::Exception);
    EXPECT_THROW(query.getColumn(index), SQLite::Exception);
    // Binding to a moved-from statement throws because it has no prepared statement anymore
    EXPECT_THROW(query.bind(1, 1), SQLite::Exception);
}

TEST(Statement, executeStep)
{
    // Create a new database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE|SQLite::OPEN_CREATE);
    EXPECT_EQ(SQLite::OK, db.getErrorCode());

    // Create a new table
    EXPECT_EQ(0, db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, msg TEXT, int INTEGER, double REAL)"));
    EXPECT_EQ(SQLite::OK, db.getErrorCode());

    // Create a first row
    EXPECT_EQ(1, db.exec("INSERT INTO test VALUES (NULL, 'first', 123, 0.123)"));
    EXPECT_EQ(1, db.getLastInsertRowid());

    // Compile a SQL query
    SQLite::Statement query(db, "SELECT * FROM test");
    EXPECT_STREQ("SELECT * FROM test", query.getQuery().c_str());
    EXPECT_EQ(4, query.getColumnCount());

    // Get the first row
    query.executeStep();
    EXPECT_TRUE (query.hasRow());
    EXPECT_FALSE(query.isDone());
    const int64_t       id      = query.getColumn(0);
    const std::string   msg     = query.getColumn(1);
    const int           integer = query.getColumn(2);
    const int64_t       integer2= query.getColumn(2);
    const double        real    = query.getColumn(3);
    EXPECT_EQ(1,        id);
    EXPECT_EQ("first",  msg);
    EXPECT_EQ(123,      integer);
    EXPECT_EQ(123,      integer2);
    EXPECT_DOUBLE_EQ(0.123, real);

    // Step one more time to discover there is nothing more
    query.executeStep();
    EXPECT_FALSE(query.hasRow());
    EXPECT_TRUE (query.isDone()); // "done" is "the end"

    // Step after "the end" throw an exception
    EXPECT_THROW(query.executeStep(), SQLite::Exception);

    // Try to insert a new row with the same PRIMARY KEY: "UNIQUE constraint failed: test.id"
    SQLite::Statement insert(db, "INSERT INTO test VALUES (1, 'impossible', 456, 0.456)");
    EXPECT_THROW(insert.executeStep(), SQLite::Exception);
    // in this case, reset() do throw again the same error
    EXPECT_THROW(insert.reset(), SQLite::Exception);

    // Try again to insert a new row with the same PRIMARY KEY (with an alternative method): "UNIQUE constraint failed: test.id"
    SQLite::Statement insert2(db, "INSERT INTO test VALUES (1, 'impossible', 456, 0.456)");
    EXPECT_THROW(insert2.exec(), SQLite::Exception);
}

TEST(Statement, tryExecuteStep)
{
    // Create a new database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE|SQLite::OPEN_CREATE);
    EXPECT_EQ(SQLite::OK, db.getErrorCode());

    // Create a new table
    EXPECT_EQ(0, db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, msg TEXT, int INTEGER, double REAL)"));
    EXPECT_EQ(SQLite::OK, db.getErrorCode());

    // Create a first row
    EXPECT_EQ(1, db.exec("INSERT INTO test VALUES (NULL, 'first', 123, 0.123)"));
    EXPECT_EQ(1, db.getLastInsertRowid());

    // Compile a SQL query
    SQLite::Statement query(db, "SELECT * FROM test");
    EXPECT_STREQ("SELECT * FROM test", query.getQuery().c_str());
    EXPECT_EQ(4, query.getColumnCount());

    // Get the first row
    EXPECT_EQ(query.tryExecuteStep(), SQLITE_ROW);
    EXPECT_TRUE (query.hasRow());
    EXPECT_FALSE(query.isDone());
    const int64_t       id      = query.getColumn(0);
    const std::string   msg     = query.getColumn(1);
    const int           integer = query.getColumn(2);
    const int64_t       integer2= query.getColumn(2);
    const double        real    = query.getColumn(3);
    EXPECT_EQ(1,        id);
    EXPECT_EQ("first",  msg);
    EXPECT_EQ(123,      integer);
    EXPECT_EQ(123,      integer2);
    EXPECT_DOUBLE_EQ(0.123, real);

    // Step one more time to discover there is nothing more
    EXPECT_EQ(query.tryExecuteStep(), SQLITE_DONE);
    EXPECT_FALSE(query.hasRow());
    EXPECT_TRUE (query.isDone()); // "done" is "the end"

    // Try to insert a new row with the same PRIMARY KEY: "UNIQUE constraint failed: test.id"
    SQLite::Statement insert(db, "INSERT INTO test VALUES (1, 'impossible', 456, 0.456)");
    EXPECT_EQ(insert.tryExecuteStep(), SQLITE_CONSTRAINT);
    // in this case, reset() do throw again the same error
    EXPECT_EQ(insert.tryReset(), SQLITE_CONSTRAINT);
}

TEST(Statement, expandedSql)
{
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    const std::string prefix = "SELECT /* long enough to exceed the expanded SQL length limit */ ";
    SQLite::Statement query(db, prefix + "?");
    query.bind(1, "abcdefghijklmnopqrstuvwxyz");

#ifdef SQLITECPP_EXPECT_DISABLED_EXPANDED_SQL
    EXPECT_THROW(query.getExpandedSQL(), SQLite::Exception);
#else
    const std::string expanded = prefix + "'abcdefghijklmnopqrstuvwxyz'";
    EXPECT_EQ(expanded, query.getExpandedSQL());

    // Recent SQLite versions enforce a minimum length limit of 30 bytes.
    // The SQL prefix exceeds the requested limit, so the first allocation must fail.
    constexpr int lengthLimit = 32;
    const int originalLimit = sqlite3_limit(db.getHandle(), SQLITE_LIMIT_LENGTH, lengthLimit);
    ASSERT_EQ(lengthLimit, sqlite3_limit(db.getHandle(), SQLITE_LIMIT_LENGTH, -1));
    EXPECT_TRUE(query.getExpandedSQL().empty());

    sqlite3_limit(db.getHandle(), SQLITE_LIMIT_LENGTH, originalLimit);
    EXPECT_EQ(expanded, query.getExpandedSQL());
#endif
}

TEST(Statement, bindings)
{
    // Create a new database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE|SQLite::OPEN_CREATE);
    EXPECT_EQ(SQLite::OK, db.getErrorCode());

    // Create a new table
    EXPECT_EQ(0, db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, msg TEXT, int INTEGER, double REAL)"));
    EXPECT_EQ(SQLite::OK, db.getErrorCode());

    // Insertion with bindable parameters
    SQLite::Statement insert(db, "INSERT INTO test VALUES (NULL, ?, ?, ?)");

    // Compile a SQL query to check the results
    SQLite::Statement query(db, "SELECT * FROM test");
    EXPECT_STREQ("SELECT * FROM test", query.getQuery().c_str());
    EXPECT_EQ(4, query.getColumnCount());

    // First row with text/int/double
    {
        const char* text = "first";
        const int integer = -123;
        const double dbl = 0.123;
        insert.bind(1, text);
        insert.bind(2, integer);
        insert.bind(3, dbl);
#ifndef SQLITECPP_EXPECT_DISABLED_EXPANDED_SQL
        EXPECT_EQ(insert.getExpandedSQL(), "INSERT INTO test VALUES (NULL, 'first', -123, 0.123)");
#endif
        EXPECT_EQ(1, insert.exec());
        EXPECT_EQ(SQLITE_DONE, db.getErrorCode());

        // Check the result
        query.executeStep();
        EXPECT_TRUE (query.hasRow());
        EXPECT_FALSE(query.isDone());
        EXPECT_EQ   (1,         query.getColumn(0).getInt64());
        EXPECT_STREQ("first",   query.getColumn(1).getText());
        EXPECT_EQ   (-123,      query.getColumn(2).getInt());
        EXPECT_EQ   (0.123,     query.getColumn(3).getDouble());
    }

    // reset() without clearbindings()
    insert.reset();

    // Second row with the same exact values because clearbindings() was not called
    {
        EXPECT_EQ(1, insert.exec());
        EXPECT_EQ(SQLITE_DONE, db.getErrorCode());

        // Check the result
        query.executeStep();
        EXPECT_TRUE (query.hasRow());
        EXPECT_FALSE(query.isDone());
        EXPECT_EQ   (2,         query.getColumn(0).getInt64());
        EXPECT_STREQ("first",   query.getColumn(1).getText());
        EXPECT_EQ   (-123,      query.getColumn(2).getInt());
        EXPECT_EQ   (0.123,     query.getColumn(3).getDouble());
    }

    // reset() with clearbindings() and no more bindings
    insert.reset();
    insert.clearBindings();

    // Third row with the all null values because clearbindings() was called
    {
        EXPECT_EQ(1, insert.exec());
        EXPECT_EQ(SQLITE_DONE, db.getErrorCode());

        // Check the resultw
        query.executeStep();
        EXPECT_TRUE (query.hasRow());
        EXPECT_FALSE(query.isDone());
        EXPECT_EQ   (3,     query.getColumn(0).getInt64());
        EXPECT_TRUE (query.isColumnNull(1));
        EXPECT_STREQ("",    query.getColumn(1).getText());
        EXPECT_TRUE (query.isColumnNull(2));
        EXPECT_EQ   (0,     query.getColumn(2).getInt());
        EXPECT_TRUE (query.isColumnNull(3));
        EXPECT_EQ   (0.0,   query.getColumn(3).getDouble());
    }

    // reset() with clearbindings() and new bindings
    insert.reset();
    insert.clearBindings();

    // Fourth row with string/int64/float
    {
        const std::string   fourth("fou\0rth", sizeof("fou\0rth") - 1);
        const int64_t       int64 = 12345678900000LL;
        const float         float32 = 0.234f;
        insert.bind(1, fourth);
        insert.bind(2, int64);
        insert.bind(3, float32);
        EXPECT_EQ(1, insert.exec());
        EXPECT_EQ(SQLITE_DONE, db.getErrorCode());

        // Check the result
        query.executeStep();
        EXPECT_TRUE (query.hasRow());
        EXPECT_FALSE(query.isDone());
        EXPECT_EQ(4,                query.getColumn(0).getInt64());
        EXPECT_EQ(fourth,           query.getColumn(1).getString());
        EXPECT_EQ(static_cast<int>(fourth.size()), query.getColumn(1).getBytes());
        EXPECT_EQ(12345678900000LL, query.getColumn(2).getInt64());
        EXPECT_FLOAT_EQ(0.234f,     (float)query.getColumn(3).getDouble());
    }

    // reset() without clearbindings()
    insert.reset();

    // Fifth row with binary buffer and a null parameter
    {
        const char buffer[] = "binary";
        insert.bind(1, buffer, sizeof(buffer));
        insert.bind(2); // bind a NULL value
        EXPECT_EQ(1, insert.exec());

        // Check the result
        query.executeStep();
        EXPECT_TRUE (query.hasRow());
        EXPECT_FALSE(query.isDone());
        EXPECT_EQ(5,                query.getColumn(0).getInt64());
        EXPECT_STREQ(buffer,        query.getColumn(1).getText());
        EXPECT_TRUE (query.isColumnNull(2));
        EXPECT_EQ(0,                query.getColumn(2).getInt());
        EXPECT_FLOAT_EQ(0.234f,     (float)query.getColumn(3).getDouble());
    }


    // reset() without clearbindings()
    insert.reset();

    // Sixth row with uint32_t unsigned value and a long value (which is either a 32b int or a 64b int64_t)
    {
        const uint32_t  uint32 = 4294967295U;
        const int64_t   integer = -123;
        insert.bind(2, uint32);
        insert.bind(3, integer);
        EXPECT_EQ(1, insert.exec());
        EXPECT_EQ(SQLITE_DONE, db.getErrorCode());

        // Check the result
        query.executeStep();
        EXPECT_TRUE(query.hasRow());
        EXPECT_FALSE(query.isDone());
        EXPECT_EQ(6, query.getColumn(0).getInt64());
        EXPECT_EQ(4294967295U, query.getColumn(2).getUInt());
        EXPECT_EQ(-123, query.getColumn(3).getInt());
    }


    // reset() without clearbindings()
    insert.reset();

    // Seventh row using another variant of int64 type
    {
        const int64_t   int64 = 12345678900000LL;
        insert.bind(2, int64);
        EXPECT_EQ(1, insert.exec());
        EXPECT_EQ(SQLITE_DONE, db.getErrorCode());

        // Check the result
        query.executeStep();
        EXPECT_TRUE(query.hasRow());
        EXPECT_FALSE(query.isDone());
        EXPECT_EQ(7, query.getColumn(0).getInt64());
        EXPECT_EQ(12345678900000LL, query.getColumn(2).getInt64());
    }
}

TEST(Statement, stringView)
{
    // Create a new database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE|SQLite::OPEN_CREATE);
    EXPECT_EQ(SQLite::OK, db.getErrorCode());

    // Create a new table
    EXPECT_EQ(0, db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY,"
                         " txt1 TEXT, txt2 TEXT, bin1 BLOB, bin2 BLOB)"));
    EXPECT_EQ(SQLite::OK, db.getErrorCode());

    // Insertion with bindable parameters
    SQLite::Statement insert(db, "INSERT INTO test VALUES (NULL, ?, ?, ?, ?)");

    // Compile a SQL query to check the results
    SQLite::Statement query(db, "SELECT * FROM test ORDER BY id DESC LIMIT 1");
    EXPECT_EQ(5, query.getColumnCount());

    std::string_view sv1, sv2;
    auto test_sv = [&](const bool noCopy)
    {
        // Insert row
        if (noCopy)
        {
            insert.bindNoCopy(1, sv1);
            insert.bindNoCopy(2, sv2);
            insert.bindNoCopy(3, sv1);
            insert.bindNoCopy(4, sv2);
        }
        else
        {
            insert.bind(1, sv1);
            insert.bind(2, sv2);
            insert.bind(3, sv1);
            insert.bind(4, sv2);
        }
        EXPECT_EQ(1, insert.exec());
        EXPECT_EQ(SQLITE_DONE, db.getErrorCode());

        // Reset before each SELECT: a running cursor is not required to see new inserts.
        // Note: memcmp returns 0 when n=0 (C11 -- 7.24.1.2)
        query.reset();
        ASSERT_TRUE(query.executeStep());
        EXPECT_TRUE(   query.getColumn(1).isText());
        EXPECT_EQ(sv1, query.getColumn(1).getStringView());
        EXPECT_EQ(sv2, query.getColumn(2).getStringView());
        EXPECT_TRUE(   query.getColumn(2).isText());
        EXPECT_EQ(sv1, query.getColumn(1).getString());
        EXPECT_EQ(sv2, query.getColumn(2).getString());
        EXPECT_EQ(sv1.size(), query.getColumn(1).getBytes());
        EXPECT_EQ(0, memcmp(sv1.data() == nullptr ? "" : sv1.data(),
                            query.getColumn(1).getText(), sv1.size()));
        EXPECT_EQ(sv2.size(), query.getColumn(2).getBytes());
        EXPECT_EQ(0, memcmp(sv2.data() == nullptr ? "" : sv2.data(),
                            query.getColumn(2).getText(), sv2.size()));
        EXPECT_TRUE(   query.getColumn(3).isText());
        EXPECT_EQ(sv1, query.getColumn(3).getStringView());
        EXPECT_EQ(sv2, query.getColumn(4).getStringView());
        EXPECT_TRUE(   query.getColumn(4).isText());
        EXPECT_EQ(sv1, query.getColumn(3).getString());
        EXPECT_EQ(sv2, query.getColumn(4).getString());
        EXPECT_EQ(sv1.size(), query.getColumn(3).getBytes());
        const void* pData = query.getColumn(3).getBlob();
        EXPECT_EQ(0, memcmp(sv1.data() == nullptr ? "" : sv1.data(),
                            pData == nullptr ? "" : pData, sv1.size()));
        EXPECT_EQ(sv2.size(), query.getColumn(4).getBytes());
        pData = query.getColumn(4).getBlob();
        EXPECT_EQ(0, memcmp(sv2.data() == nullptr ? "" : sv2.data(),
                            pData == nullptr ? "" : pData, sv2.size()));
    };

    // Non-empty
    const char* text = "123\0test";
    sv1 = std::string_view(text, 8);
    sv2 = "abcd";
    test_sv(false);
    insert.reset();
    test_sv(true);
    insert.reset();

    // Empty
    sv1 = std::string_view();
    sv2 = "";
    test_sv(false);
    insert.reset();
    test_sv(true);

    // Test insert with named bindings
    SQLite::Statement insert2(db, "INSERT INTO test VALUES (NULL, @txt1, @txt2, @bin1, @bin2)");
    sv1 = "abc";
    sv2 = "def";
    insert2.bind("@txt1", sv1);
    insert2.bind(std::string("@txt2"), sv2);
    insert2.bindNoCopy("@bin1", sv1);
    insert2.bindNoCopy(std::string("@bin2"), sv2);
    EXPECT_EQ(1, insert2.exec());
    query.reset();
    ASSERT_TRUE(query.executeStep());
    EXPECT_TRUE(sv1 == query.getColumn(1).getStringView());
    EXPECT_TRUE(sv2 == query.getColumn(2).getStringView());
    EXPECT_TRUE(sv1 == query.getColumn(3).getStringView());
    EXPECT_TRUE(sv2 == query.getColumn(4).getStringView());
}

namespace
{

template<typename Parameter, typename Value, typename = void>
struct CanBindNoCopy : std::false_type
{
};

template<typename Parameter, typename Value>
struct CanBindNoCopy<Parameter, Value, std::void_t<decltype(
    std::declval<SQLite::Statement&>().bindNoCopy(std::declval<Parameter>(), std::declval<Value>()))>>
    : std::true_type
{
};

template<typename Parameter>
void checkStringBindings()
{
    static_assert(!CanBindNoCopy<Parameter, std::string&&>::value);
    static_assert(!CanBindNoCopy<Parameter, const std::string&&>::value);
    static_assert(CanBindNoCopy<Parameter, std::string&>::value);
    static_assert(CanBindNoCopy<Parameter, const std::string&>::value);
    static_assert(CanBindNoCopy<Parameter, const char*>::value);
    static_assert(CanBindNoCopy<Parameter, std::nullptr_t>::value);
    static_assert(CanBindNoCopy<Parameter, const char(&)[5]>::value);
    static_assert(CanBindNoCopy<Parameter, std::string_view>::value);

    static_assert(std::is_same_v<void, decltype(
        std::declval<SQLite::Statement&>().bind(std::declval<Parameter>(), std::declval<std::string&&>()))>);
    static_assert(std::is_same_v<void, decltype(
        std::declval<SQLite::Statement&>().bind(std::declval<Parameter>(), std::declval<const std::string&&>()))>);
}

} // namespace

TEST(Statement, bindNoCopyStringOverloads)
{
    checkStringBindings<int>();
    checkStringBindings<const char*>();
    checkStringBindings<const std::string&>();
    checkStringBindings<std::string&&>();
}

TEST(Statement, textBindingOverloads)
{
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    const auto testBindings = [&](const auto& aParameter)
    {
        const std::string value("a\0b", 3);
        const char slice[] = {'x', 'y', 'z'};
        SQLite::Statement query(db, "SELECT :value");
        const auto checkText = [&](const std::string_view aExpected)
        {
            ASSERT_TRUE(query.executeStep());
            EXPECT_TRUE(query.getColumn(0).isText());
            EXPECT_EQ(aExpected, query.getColumn(0).getStringView());
            EXPECT_EQ(aExpected.size(), query.getColumn(0).getBytes());
            query.reset();
        };
        const auto checkNull = [&]()
        {
            ASSERT_TRUE(query.executeStep());
            EXPECT_TRUE(query.isColumnNull(0));
            query.reset();
        };

        // Copying bindings must not depend on the caller's storage after bind() returns.
        {
            std::string temporary(value);
            query.bind(aParameter, temporary);
            temporary[0] = 'z';
        }
        checkText(value);
        query.bind(aParameter, std::string("temporary"));
        checkText("temporary");
        query.bind(aParameter, "literal");
        checkText("literal");
        query.bind(aParameter, std::string_view(slice, 2));
        checkText("xy");
        query.bind(aParameter, std::string());
        checkText("");
        query.bind(aParameter, std::string_view());
        checkText("");
        query.bind(aParameter, static_cast<const char*>(nullptr));
        checkNull();

        query.bindNoCopy(aParameter, value);
        checkText(value);
        checkText(value); // reset() preserves the binding.
        query.bindNoCopy(aParameter, "literal");
        checkText("literal");
        query.bindNoCopy(aParameter, std::string_view(slice, 2));
        checkText("xy");
        query.bindNoCopy(aParameter, std::string_view());
        checkText("");
        query.bindNoCopy(aParameter, nullptr);
        checkNull();
        query.clearBindings();

        query.bind(aParameter, slice, 2);
        ASSERT_TRUE(query.executeStep());
        EXPECT_TRUE(query.getColumn(0).isBlob());
        EXPECT_EQ("xy", query.getColumn(0).getString());
        query.reset();
        query.bindNoCopy(aParameter, slice, 2);
        ASSERT_TRUE(query.executeStep());
        EXPECT_TRUE(query.getColumn(0).isBlob());
        EXPECT_EQ("xy", query.getColumn(0).getString());
    };

    testBindings(1);
    testBindings(":value");
    testBindings(std::string(":value"));
}

TEST(Statement, bindNoCopy)
{
    // Create a new database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE|SQLite::OPEN_CREATE);
    EXPECT_EQ(SQLite::OK, db.getErrorCode());

    // Create a new table
    EXPECT_EQ(0, db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, txt1 TEXT, txt2 TEXT, binary BLOB)"));
    EXPECT_EQ(SQLite::OK, db.getErrorCode());

    // Insertion with bindable parameters
    SQLite::Statement insert(db, "INSERT INTO test VALUES (NULL, ?, ?, ?)");

    // Compile a SQL query to check the results
    SQLite::Statement query(db, "SELECT * FROM test");
    EXPECT_STREQ("SELECT * FROM test", query.getQuery().c_str());
    EXPECT_EQ(4, query.getColumnCount());

    // Insert one row with all variants of bindNoCopy()
    {
        const char*         txt1   = "first";
        const std::string   txt2("sec\0nd", sizeof("sec\0nd") - 1);
        const char          blob[] = {'b','l','\0','b'};
        insert.bindNoCopy(1, txt1);
        insert.bindNoCopy(2, txt2);
        insert.bindNoCopy(3, blob, sizeof(blob));
        EXPECT_EQ(1, insert.exec());
        EXPECT_EQ(SQLITE_DONE, db.getErrorCode());

        // Check the result
        query.executeStep();
        EXPECT_TRUE(query.hasRow());
        EXPECT_FALSE(query.isDone());
        EXPECT_EQ(1, query.getColumn(0).getInt64());
        EXPECT_STREQ(txt1, query.getColumn(1).getText());
        EXPECT_EQ(txt2, query.getColumn(2).getString());
        EXPECT_EQ(static_cast<int>(txt2.size()), query.getColumn(2).getBytes());
        EXPECT_EQ(0, memcmp(blob, &query.getColumn(3).getString()[0], sizeof(blob)));
        insert.clearBindings();
    }
}

TEST(Statement, bind64)
{
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);

    const char copyIndex[] = {'c', '\0', 'i'};
    const char copyName[] = {'c', '\0', 'n'};
    const char copyStringName[] = {'c', '\0', 's'};
    const char noCopyIndex[] = {'n', '\0', 'i'};
    const char noCopyName[] = {'n', '\0', 'n'};

    SQLite::Statement query(db, "SELECT :copyIndex, :copyName, :copyStringName, :noCopyIndex, :noCopyName");

    query.bind64(1, copyIndex, static_cast<uint64_t>(sizeof(copyIndex)));
    query.bind64(":copyName", copyName, static_cast<uint64_t>(sizeof(copyName)));
    query.bind64(std::string(":copyStringName"), copyStringName, static_cast<uint64_t>(sizeof(copyStringName)));
    query.bindNoCopy64(4, noCopyIndex, static_cast<uint64_t>(sizeof(noCopyIndex)));
    query.bindNoCopy64(std::string(":noCopyName"), noCopyName, static_cast<uint64_t>(sizeof(noCopyName)));

    ASSERT_TRUE(query.executeStep());
    ASSERT_EQ(static_cast<int>(sizeof(copyIndex)), query.getColumn(0).getBytes());
    ASSERT_EQ(static_cast<int>(sizeof(copyName)), query.getColumn(1).getBytes());
    ASSERT_EQ(static_cast<int>(sizeof(copyStringName)), query.getColumn(2).getBytes());
    ASSERT_EQ(static_cast<int>(sizeof(noCopyIndex)), query.getColumn(3).getBytes());
    ASSERT_EQ(static_cast<int>(sizeof(noCopyName)), query.getColumn(4).getBytes());
    EXPECT_EQ(0, memcmp(copyIndex, query.getColumn(0).getBlob(), sizeof(copyIndex)));
    EXPECT_EQ(0, memcmp(copyName, query.getColumn(1).getBlob(), sizeof(copyName)));
    EXPECT_EQ(0, memcmp(copyStringName, query.getColumn(2).getBlob(), sizeof(copyStringName)));
    EXPECT_EQ(0, memcmp(noCopyIndex, query.getColumn(3).getBlob(), sizeof(noCopyIndex)));
    EXPECT_EQ(0, memcmp(noCopyName, query.getColumn(4).getBlob(), sizeof(noCopyName)));

    SQLite::Statement oversized(db, "SELECT ?");
    const uint64_t oversizedLength = static_cast<uint64_t>(INT_MAX) + 1U;
    EXPECT_THROW(oversized.bind64(1, copyIndex, oversizedLength), SQLite::Exception);
    EXPECT_THROW(oversized.bindNoCopy64(1, noCopyIndex, oversizedLength), SQLite::Exception);
}

TEST(Statement, emptyBlobBinding)
{
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    SQLite::Statement query(db, "SELECT ?1");

    const auto checkBinding = [&](const bool bExpectBlob)
    {
        ASSERT_TRUE(query.executeStep());
        EXPECT_EQ(bExpectBlob, query.getColumn(0).isBlob());
        EXPECT_EQ(!bExpectBlob, query.isColumnNull(0));
        EXPECT_EQ(0, query.getColumn(0).getBytes());
        query.reset();
    };
    const auto testBindings = [&](const void* apData, const int aSize, const bool bExpectBlob)
    {
        // Start from an integer to ensure each call replaces the binding.
        query.bind(1, 1);
        query.bind(1, apData, aSize);
        checkBinding(bExpectBlob);
        query.bind(1, 1);
        query.bind64(1, apData, static_cast<uint64_t>(aSize));
        checkBinding(bExpectBlob);
        query.bind(1, 1);
        query.bindNoCopy(1, apData, aSize);
        checkBinding(bExpectBlob);
        query.bind(1, 1);
        query.bindNoCopy64(1, apData, static_cast<uint64_t>(aSize));
        checkBinding(bExpectBlob);
    };

    // Empty containers may return either a null or non-null data pointer.
    testBindings(nullptr, 0, true);
    testBindings("", 0, true);

    // Preserve native SQLite's behavior for null pointers with a positive size.
    testBindings(nullptr, 1, false);

    query.bind(1, "", 0);
    query.bind(1);
    checkBinding(false);
}

TEST(Statement, bindByName)
{
    // Create a new database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE|SQLite::OPEN_CREATE);
    EXPECT_EQ(SQLite::OK, db.getErrorCode());

    // Create a new table
    EXPECT_EQ(0, db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, msg TEXT, int INTEGER, long INTEGER, double REAL)"));
    EXPECT_EQ(SQLite::OK, db.getErrorCode());

    // Insertion with bindable parameters
    SQLite::Statement insert(db, "INSERT INTO test VALUES (NULL, @msg, @int, @long, @double)");

    // First row with text/int/double
    insert.bind("@msg",      "first");
    insert.bind("@int",      123);
    insert.bind("@long",      -123);
    insert.bind("@double",   0.123);
    EXPECT_EQ(1, insert.exec());
    EXPECT_EQ(SQLITE_DONE, db.getErrorCode());

    // Compile a SQL query to check the result
    SQLite::Statement query(db, "SELECT * FROM test");
    EXPECT_STREQ("SELECT * FROM test", query.getQuery().c_str());
    EXPECT_EQ(5, query.getColumnCount());

    // Check the result
    query.executeStep();
    EXPECT_TRUE (query.hasRow());
    EXPECT_FALSE(query.isDone());
    EXPECT_EQ   (1,         query.getColumn(0).getInt64());
    EXPECT_STREQ("first",   query.getColumn(1).getText());
    EXPECT_EQ   (123,       query.getColumn(2).getInt());
    EXPECT_EQ   (-123,      query.getColumn(3).getInt());
    EXPECT_EQ   (0.123,     query.getColumn(4).getDouble());

    // reset() with clearbindings() and new bindings
    insert.reset();
    insert.clearBindings();

    // Second row with string/int64/float
    {
        const std::string   second("second");
        const int32_t       int32 = -123;
        const int64_t       int64 = 12345678900000LL;
        const float         float32 = 0.234f;
        insert.bind("@msg",      second);
        insert.bind("@int",      int32);
        insert.bind("@long",     int64);
        insert.bind("@double",   float32);
        EXPECT_EQ(1, insert.exec());
        EXPECT_EQ(SQLITE_DONE, db.getErrorCode());

        // Check the result
        query.executeStep();
        EXPECT_TRUE (query.hasRow());
        EXPECT_FALSE(query.isDone());
        EXPECT_EQ(2,                query.getColumn(0).getInt64());
        EXPECT_EQ(second,           query.getColumn(1).getText());
        EXPECT_EQ(-123,             query.getColumn(2).getInt());
        EXPECT_EQ(12345678900000LL, query.getColumn(3).getInt64());
        EXPECT_FLOAT_EQ(0.234f,     (float)query.getColumn(4).getDouble());
    }

    // reset() without clearbindings()
    insert.reset();

    // Third row with binary buffer and a null parameter
    {
        const char buffer[] = "binary";
        insert.bind("@msg", buffer, sizeof(buffer));
        insert.bind("@int"); // bind a NULL value
        EXPECT_EQ(1, insert.exec());

        // Check the result
        query.executeStep();
        EXPECT_TRUE (query.hasRow());
        EXPECT_FALSE(query.isDone());
        EXPECT_EQ(3,                query.getColumn(0).getInt64());
        EXPECT_STREQ(buffer,        query.getColumn(1).getText());
        EXPECT_TRUE (query.isColumnNull(2));
        EXPECT_EQ(0,                query.getColumn(2).getInt());
        EXPECT_FLOAT_EQ(0.234f,     (float)query.getColumn(4).getDouble());
    }

    // reset() without clearbindings()
    insert.reset();

    // Fourth row with uint32_t unsigned value and int64_t 64bits value
    {
        const uint32_t  uint32 = 4294967295U;
        const int64_t   int64 = 12345678900000LL;
        insert.bind("@int", uint32);
        insert.bind("@long", int64);
        EXPECT_EQ(1, insert.exec());
        EXPECT_EQ(SQLITE_DONE, db.getErrorCode());

        // Check the result
        query.executeStep();
        EXPECT_TRUE(query.hasRow());
        EXPECT_FALSE(query.isDone());
        EXPECT_EQ(4, query.getColumn(0).getInt64());
        EXPECT_EQ(4294967295U, query.getColumn(2).getUInt());
        EXPECT_EQ(12345678900000LL, query.getColumn(3).getInt64());
    }
}


TEST(Statement, bindByNameString)
{
    // Create a new database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    EXPECT_EQ(SQLite::OK, db.getErrorCode());

    // Create a new table
    EXPECT_EQ(0, db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, msg TEXT, int INTEGER, double REAL, long INTEGER)"));
    EXPECT_EQ(SQLite::OK, db.getErrorCode());

    // Insertion with bindable parameters
    SQLite::Statement insert(db, "INSERT INTO test VALUES (NULL, @msg, @int, @double, @long)");

    const std::string amsg = "@msg";
    const std::string aint = "@int";
    const std::string along = "@long";
    const std::string adouble = "@double";

    // First row with text/int/double
    insert.bind(amsg, "first");
    insert.bind(aint, 123);
    insert.bind(along, -123);
    insert.bind(adouble, 0.123);
    EXPECT_EQ(1, insert.exec());
    EXPECT_EQ(SQLITE_DONE, db.getErrorCode());

    // Compile a SQL query to check the result
    SQLite::Statement query(db, "SELECT * FROM test");
    EXPECT_STREQ("SELECT * FROM test", query.getQuery().c_str());
    EXPECT_EQ(5, query.getColumnCount());

    // Check the result
    query.executeStep();
    EXPECT_TRUE(query.hasRow());
    EXPECT_FALSE(query.isDone());
    EXPECT_EQ(1, query.getColumn(0).getInt64());
    EXPECT_STREQ("first", query.getColumn(1).getText());
    EXPECT_EQ(123, query.getColumn(2).getInt());
    EXPECT_DOUBLE_EQ(0.123, query.getColumn(3).getDouble());
    EXPECT_EQ(-123, query.getColumn(4).getInt());

    // reset() with clearbindings() and new bindings
    insert.reset();
    insert.clearBindings();

    // Second row with string/int64/float
    {
        const std::string   second("second");
        const int64_t       int64 = 12345678900000LL;
        const int64_t       integer = -123;
        const float         float32 = 0.234f;
        insert.bind(amsg, second);
        insert.bind(aint, int64);
        insert.bind(adouble, float32);
        insert.bind(along, integer);
        EXPECT_EQ(1, insert.exec());
        EXPECT_EQ(SQLITE_DONE, db.getErrorCode());

        // Check the result
        query.executeStep();
        EXPECT_TRUE(query.hasRow());
        EXPECT_FALSE(query.isDone());
        EXPECT_EQ(2, query.getColumn(0).getInt64());
        EXPECT_EQ(second, query.getColumn(1).getText());
        EXPECT_EQ(12345678900000LL, query.getColumn(2).getInt64());
        EXPECT_FLOAT_EQ(0.234f, (float)query.getColumn(3).getDouble());
        EXPECT_EQ(-123, query.getColumn(4).getInt());
    }

    // reset() without clearbindings()
    insert.reset();

    // Third row with binary buffer and a null parameter
    {
        const char buffer[] = "binary";
        insert.bind(amsg, buffer, sizeof(buffer));
        insert.bind(aint); // bind a NULL value
        EXPECT_EQ(1, insert.exec());

        // Check the result
        query.executeStep();
        EXPECT_TRUE(query.hasRow());
        EXPECT_FALSE(query.isDone());
        EXPECT_EQ(3, query.getColumn(0).getInt64());
        EXPECT_STREQ(buffer, query.getColumn(1).getText());
        EXPECT_TRUE(query.isColumnNull(2));
        EXPECT_EQ(0, query.getColumn(2).getInt());
        EXPECT_FLOAT_EQ(0.234f, (float)query.getColumn(3).getDouble());
    }

    // reset() without clearbindings()
    insert.reset();

    // Fourth row with uint32_t unsigned value and int64_t 64bits value
    {
        const uint32_t  uint32 = 4294967295U;
        const int64_t   int64 = 12345678900000LL;
        insert.bind(aint, uint32);
        insert.bind(along, int64);
        EXPECT_EQ(1, insert.exec());
        EXPECT_EQ(SQLITE_DONE, db.getErrorCode());

        // Check the result
        query.executeStep();
        EXPECT_TRUE(query.hasRow());
        EXPECT_FALSE(query.isDone());
        EXPECT_EQ(4, query.getColumn(0).getInt64());
        EXPECT_EQ(4294967295U, query.getColumn(2).getUInt());
        EXPECT_EQ(12345678900000LL, query.getColumn(4).getInt64());
    }
}

TEST(Statement, bindNoCopyByName)
{
    // Create a new database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE|SQLite::OPEN_CREATE);
    EXPECT_EQ(SQLite::OK, db.getErrorCode());

    // Create a new table
    EXPECT_EQ(0, db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, txt1 TEXT, txt2 TEXT, binary BLOB)"));
    EXPECT_EQ(SQLite::OK, db.getErrorCode());

    // Insertion with bindable parameters
    SQLite::Statement insert(db, "INSERT INTO test VALUES (NULL, @txt1, @txt2, @blob)");

    // Compile a SQL query to check the results
    SQLite::Statement query(db, "SELECT * FROM test");
    EXPECT_STREQ("SELECT * FROM test", query.getQuery().c_str());
    EXPECT_EQ(4, query.getColumnCount());

    // Insert one row with all variants of bindNoCopy()
    {
        const char*         txt1 = "first";
        const std::string   txt2("sec\0nd", sizeof("sec\0nd") - 1);
        const char          blob[] = { 'b','l','\0','b' };
        insert.bindNoCopy("@txt1", txt1);
        insert.bindNoCopy("@txt2", txt2);
        insert.bindNoCopy("@blob", blob, sizeof(blob));
        EXPECT_EQ(1, insert.exec());
        EXPECT_EQ(1, db.getLastInsertRowid());
        EXPECT_EQ(SQLITE_DONE, db.getErrorCode());

        // Check the result
        query.executeStep();
        EXPECT_TRUE(query.hasRow());
        EXPECT_FALSE(query.isDone());
        EXPECT_EQ(1, query.getColumn(0).getInt64());
        EXPECT_STREQ(txt1, query.getColumn(1).getText());
        EXPECT_EQ(txt2, query.getColumn(2).getString());
        EXPECT_EQ(static_cast<int>(txt2.size()), query.getColumn(2).getBytes());
        EXPECT_EQ(0, memcmp(blob, &query.getColumn(3).getString()[0], sizeof(blob)));
        insert.clearBindings();
    }

    insert.reset();
    query.reset();

    // Insert a second row with all variants of bindNoCopy() using std::string names
    {
        const std::string   atxt1 = "@txt1";
        const std::string   atxt2 = "@txt2";
        const std::string   ablob = "@blob";
        const char*         txt1 = "first2";
        const std::string   txt2("sec\0nd2", sizeof("sec\0nd2") - 1);
        const char          blob[] = { 'b','l','\0','b','2' };
        insert.bindNoCopy(atxt1, txt1);
        insert.bindNoCopy(atxt2, txt2);
        insert.bindNoCopy(ablob, blob, sizeof(blob));
        EXPECT_EQ(1, insert.exec());
        EXPECT_EQ(2, db.getLastInsertRowid());
        EXPECT_EQ(SQLITE_DONE, db.getErrorCode());

        // Check the result
        query.executeStep(); // pass on the first row
        query.executeStep();
        EXPECT_TRUE(query.hasRow());
        EXPECT_FALSE(query.isDone());
        EXPECT_EQ(2, query.getColumn(0).getInt64());
        EXPECT_STREQ(txt1, query.getColumn(1).getText());
        EXPECT_EQ(txt2, query.getColumn(2).getString());
        EXPECT_EQ(static_cast<int>(txt2.size()), query.getColumn(2).getBytes());
        EXPECT_EQ(0, memcmp(blob, &query.getColumn(3).getString()[0], sizeof(blob)));
        insert.clearBindings();
    }
}

TEST(Statement, isColumnNull)
{
    // Create a new database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE|SQLite::OPEN_CREATE);
    ASSERT_EQ(SQLite::OK, db.getErrorCode());

    // Create a new table
    EXPECT_EQ(0, db.exec("CREATE TABLE test (msg TEXT, int INTEGER, double REAL)"));
    ASSERT_EQ(SQLite::OK, db.getErrorCode());

    // Create a first row with no null values, then other rows with each time a NULL value
    ASSERT_EQ(1, db.exec("INSERT INTO test VALUES ('first', 123,  0.123)"));
    ASSERT_EQ(1, db.exec("INSERT INTO test VALUES (NULL,      123,  0.123)"));
    ASSERT_EQ(1, db.exec("INSERT INTO test VALUES ('first', NULL, 0.123)"));
    ASSERT_EQ(1, db.exec("INSERT INTO test VALUES ('first', 123,  NULL)"));

    // Compile a SQL query
    const std::string select("SELECT * FROM test");
    SQLite::Statement query(db, select);
    EXPECT_EQ(select, query.getQuery());
    EXPECT_EQ(3, query.getColumnCount());

    // Get the first non-null row
    query.executeStep();
    EXPECT_TRUE (query.hasRow());
    EXPECT_FALSE(query.isDone());
    EXPECT_THROW(query.isColumnNull(-1), SQLite::Exception);
    EXPECT_EQ(false, query.isColumnNull(0));
    EXPECT_EQ(false, query.isColumnNull(1));
    EXPECT_EQ(false, query.isColumnNull(2));
    EXPECT_THROW(query.isColumnNull(3), SQLite::Exception);

    // Get the second row with null text
    query.executeStep();
    EXPECT_TRUE (query.hasRow());
    EXPECT_FALSE(query.isDone());
    EXPECT_THROW(query.isColumnNull(-1), SQLite::Exception);
    EXPECT_EQ(true, query.isColumnNull(0));
    EXPECT_EQ(false, query.isColumnNull(1));
    EXPECT_EQ(false, query.isColumnNull(2));
    EXPECT_THROW(query.isColumnNull(3), SQLite::Exception);

    // Get the second row with null integer
    query.executeStep();
    EXPECT_TRUE (query.hasRow());
    EXPECT_FALSE(query.isDone());
    EXPECT_THROW(query.isColumnNull(-1), SQLite::Exception);
    EXPECT_EQ(false, query.isColumnNull(0));
    EXPECT_EQ(true, query.isColumnNull(1));
    EXPECT_EQ(false, query.isColumnNull(2));
    EXPECT_THROW(query.isColumnNull(3), SQLite::Exception);

    // Get the third row with null float
    query.executeStep();
    EXPECT_TRUE (query.hasRow());
    EXPECT_FALSE(query.isDone());
    EXPECT_THROW(query.isColumnNull(-1), SQLite::Exception);
    EXPECT_EQ(false, query.isColumnNull(0));
    EXPECT_EQ(false, query.isColumnNull(1));
    EXPECT_EQ(true, query.isColumnNull(2));
    EXPECT_THROW(query.isColumnNull(3), SQLite::Exception);
}

TEST(Statement, isColumnNullByName)
{
    // Create a new database
    SQLite::Database db(":memory:", SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE);
    ASSERT_EQ(SQLITE_OK, db.getErrorCode());

    // Create a new table
    EXPECT_EQ(0, db.exec("CREATE TABLE test (msg TEXT, int INTEGER, double REAL)"));
    ASSERT_EQ(SQLITE_OK, db.getErrorCode());

    // Create a first row with no null values, then other rows with each time a NULL value
    ASSERT_EQ(1, db.exec("INSERT INTO test VALUES ('first', 123,  0.123)"));
    ASSERT_EQ(1, db.exec("INSERT INTO test VALUES (NULL,      123,  0.123)"));
    ASSERT_EQ(1, db.exec("INSERT INTO test VALUES ('first', NULL, 0.123)"));
    ASSERT_EQ(1, db.exec("INSERT INTO test VALUES ('first', 123,  NULL)"));

    // Compile a SQL query
    const std::string select("SELECT * FROM test");
    SQLite::Statement query(db, select);
    EXPECT_EQ(select, query.getQuery());
    EXPECT_EQ(3, query.getColumnCount());

    // Get the first non-null row
    query.executeStep();
    EXPECT_TRUE (query.hasRow());
    EXPECT_FALSE(query.isDone());
    EXPECT_THROW(query.isColumnNull(""), SQLite::Exception);
    EXPECT_EQ(false, query.isColumnNull("msg"));
    EXPECT_EQ(false, query.isColumnNull("int"));
    EXPECT_EQ(false, query.isColumnNull("double"));
    EXPECT_THROW(query.isColumnNull(3), SQLite::Exception);

    // Get the second row with null text
    query.executeStep();
    EXPECT_TRUE (query.hasRow());
    EXPECT_FALSE(query.isDone());
    EXPECT_THROW(query.isColumnNull(""), SQLite::Exception);
    EXPECT_EQ(true, query.isColumnNull("msg"));
    EXPECT_EQ(false, query.isColumnNull(1));
    EXPECT_EQ(false, query.isColumnNull("double"));
    EXPECT_THROW(query.isColumnNull(3), SQLite::Exception);

    // Get the second row with null integer
    query.executeStep();
    EXPECT_TRUE (query.hasRow());
    EXPECT_FALSE(query.isDone());
    EXPECT_THROW(query.isColumnNull(""), SQLite::Exception);
    EXPECT_EQ(false, query.isColumnNull("msg"));
    EXPECT_EQ(true, query.isColumnNull("int"));
    EXPECT_EQ(false, query.isColumnNull("double"));
    EXPECT_THROW(query.isColumnNull(3), SQLite::Exception);

    // Get the third row with null float
    query.executeStep();
    EXPECT_TRUE (query.hasRow());
    EXPECT_FALSE(query.isDone());
    EXPECT_THROW(query.isColumnNull(""), SQLite::Exception);
    EXPECT_EQ(false, query.isColumnNull("msg"));
    EXPECT_EQ(false, query.isColumnNull("int"));
    EXPECT_EQ(true, query.isColumnNull("double"));
    EXPECT_THROW(query.isColumnNull(3), SQLite::Exception);
}

TEST(Statement, getColumnByName)
{
    // Create a new database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE|SQLite::OPEN_CREATE);
    EXPECT_EQ(SQLite::OK, db.getErrorCode());
    EXPECT_EQ(SQLite::OK, db.getExtendedErrorCode());

    // Create a new table
    EXPECT_EQ(0, db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, msg TEXT, int INTEGER, double REAL)"));
    EXPECT_EQ(SQLite::OK, db.getErrorCode());
    EXPECT_EQ(SQLite::OK, db.getExtendedErrorCode());

    // Create a first row
    EXPECT_EQ(1, db.exec("INSERT INTO test VALUES (NULL, 'first', 123, 0.123)"));
    EXPECT_EQ(1, db.getLastInsertRowid());
    EXPECT_EQ(1, db.getTotalChanges());

    // Compile a SQL query
    SQLite::Statement query(db, "SELECT * FROM test");
    EXPECT_STREQ("SELECT * FROM test", query.getQuery().c_str());
    EXPECT_EQ(4, query.getColumnCount());
    query.executeStep();
    EXPECT_TRUE (query.hasRow());
    EXPECT_FALSE(query.isDone());

    // Look for non-existing columns
    EXPECT_THROW(query.getColumn("unknown"), SQLite::Exception);
    EXPECT_THROW(query.getColumn(""), SQLite::Exception);

    const std::string   msg     = query.getColumn("msg");
    const int           integer = query.getColumn("int");
    const double        real    = query.getColumn("double");
    EXPECT_EQ("first",  msg);
    EXPECT_EQ(123,      integer);
    EXPECT_DOUBLE_EQ(0.123, real);
}

TEST(Statement, getName)
{
    // Create a new database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE|SQLite::OPEN_CREATE);
    EXPECT_EQ(0, db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, msg TEXT)"));

    // Compile a SQL query, using the "id" column name as-is, but aliasing the "msg" column with new name "value"
    SQLite::Statement query(db, "SELECT id, msg as value FROM test");
    query.executeStep();

    const std::string name0 = query.getColumnName(0);
    const std::string name1 = query.getColumnName(1);
    EXPECT_EQ("id", name0);
    EXPECT_EQ("value", name1);

#ifdef SQLITE_ENABLE_COLUMN_METADATA
    // Show how to get origin names of the table columns from which theses result columns come from.
    // Requires the SQLITE_ENABLE_COLUMN_METADATA preprocessor macro to be
    // also defined at compile times of the SQLite library itself.
    const std::string oname0 = query.getColumnOriginName(0);
    const std::string oname1 = query.getColumnOriginName(1);
    EXPECT_EQ("id", oname0);
    EXPECT_EQ("msg", oname1);
#endif
}

#ifdef SQLITE_ENABLE_COLUMN_METADATA
TEST(Statement, getColumnTableName)
{
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    db.exec("CREATE TABLE first (id INTEGER)");
    db.exec("CREATE TABLE second (id INTEGER)");
    SQLite::Statement query(db, "SELECT a.id AS item, b.id, a.id + b.id, 42 "
                                "FROM first AS a JOIN second AS b ON a.id = b.id");

    EXPECT_STREQ("first", query.getColumnTableName(0));
    EXPECT_STREQ("second", query.getColumnTableName(1));
    EXPECT_EQ(nullptr, query.getColumnTableName(2));
    EXPECT_EQ(nullptr, query.getColumnTableName(3));
    EXPECT_THROW(query.getColumnTableName(-1), SQLite::Exception);
    EXPECT_THROW(query.getColumnTableName(4), SQLite::Exception);
    EXPECT_FALSE(query.executeStep());
    EXPECT_STREQ("first", query.getColumnTableName(0));

    SQLite::Statement moved(std::move(query));
    EXPECT_STREQ("second", moved.getColumnTableName(1));
    EXPECT_THROW(query.getColumnTableName(0), SQLite::Exception);
}

TEST(Statement, getColumnTableNameAfterReprepare)
{
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    db.exec("CREATE TABLE first (id INTEGER)");
    db.exec("CREATE TABLE second (id INTEGER)");
    db.exec("INSERT INTO first VALUES (1)");
    db.exec("INSERT INTO second VALUES (2)");
    db.exec("CREATE VIEW selected AS SELECT id FROM first");
    SQLite::Statement query(db, "SELECT id FROM selected");
    ASSERT_TRUE(query.executeStep());
    EXPECT_STREQ("first", query.getColumnTableName(0));
    EXPECT_STREQ("first", query.getColumn(0).getTableName());
    ASSERT_FALSE(query.executeStep());
    query.reset();

    db.exec("DROP VIEW selected");
    db.exec("CREATE VIEW selected AS SELECT id FROM second");
    ASSERT_TRUE(query.executeStep());
    EXPECT_EQ(2, query.getColumn(0).getInt());
    EXPECT_STREQ("second", query.getColumnTableName(0));
    EXPECT_STREQ("second", query.getColumn(0).getTableName());
}
#endif


TEST(Statement, columnNamesAfterReprepare)
{
    const std::string firstName = "column_name_longer_than_small_string_buffer_first";
    const std::string secondName = "column_name_longer_than_small_string_buffer_second";
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    db.exec("CREATE TABLE source (a INTEGER, b INTEGER)");
    db.exec("INSERT INTO source VALUES (11, 22)");
    db.exec("CREATE VIEW selected AS SELECT a AS " + firstName + ", b AS " + secondName + " FROM source");

    SQLite::Statement query(db, "SELECT * FROM selected");
    ASSERT_TRUE(query.executeStep());
    EXPECT_EQ(2, query.getColumnCount());
    for (int i = 0; i < 10; ++i)
    {
        EXPECT_EQ(0, query.getColumnIndex(firstName.c_str()));
        EXPECT_EQ(1, query.getColumnIndex(secondName.c_str()));
    }
    EXPECT_THROW(query.getColumnIndex("column_name_longer_than_small_string_buffer_third"), SQLite::Exception);
    EXPECT_EQ(11, query.getColumn(firstName.c_str()).getInt());
    EXPECT_EQ(22, query.getColumn(secondName.c_str()).getInt());
    query.reset();

    // Same columns, different indexes: the cached name-to-index mapping must be replaced.
    db.exec("DROP VIEW selected");
    db.exec("CREATE VIEW selected AS SELECT b AS " + secondName + ", a AS " + firstName + " FROM source");
    ASSERT_TRUE(query.executeStep());
    EXPECT_EQ(2, query.getColumnCount());
    for (int i = 0; i < 10; ++i)
    {
        EXPECT_EQ(1, query.getColumnIndex(firstName.c_str()));
        EXPECT_EQ(0, query.getColumnIndex(secondName.c_str()));
    }
    EXPECT_EQ(11, query.getColumn(firstName.c_str()).getInt());
    EXPECT_EQ(22, query.getColumn(secondName.c_str()).getInt());
    query.reset();

    // Same count, different names: obsolete names must no longer be accepted.
    db.exec("DROP VIEW selected");
    db.exec("CREATE VIEW selected AS SELECT b AS " + secondName + ", NULL AS added FROM source");
    ASSERT_TRUE(query.executeStep());
    EXPECT_EQ(2, query.getColumnCount());
    EXPECT_THROW(query.getColumnIndex(firstName.c_str()), SQLite::Exception);
    EXPECT_THROW(query.getColumn(firstName.c_str()), SQLite::Exception);
    EXPECT_EQ(0, query.getColumnIndex(secondName.c_str()));
    EXPECT_EQ(1, query.getColumnIndex("added"));
    EXPECT_EQ(22, query.getColumn(secondName.c_str()).getInt());
    EXPECT_FALSE(query.isColumnNull(secondName.c_str()));
    EXPECT_TRUE(query.isColumnNull("added"));
}

TEST(Statement, columnCountAfterReprepare)
{
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    db.exec("CREATE TABLE source (a INTEGER, b INTEGER)");
    db.exec("INSERT INTO source VALUES (11, 22)");
    db.exec("CREATE VIEW selected AS SELECT a FROM source");

    SQLite::Statement query(db, "SELECT * FROM selected");
    ASSERT_EQ(SQLITE_ROW, query.tryExecuteStep());
    EXPECT_EQ(1, query.getColumnCount());
    EXPECT_EQ(11, query.getColumn(0).getInt());
    query.reset();

    db.exec("DROP VIEW selected");
    db.exec("CREATE VIEW selected AS SELECT a, b, NULL AS extra FROM source");
    ASSERT_EQ(SQLITE_ROW, query.tryExecuteStep());
    EXPECT_EQ(3, query.getColumnCount());
    EXPECT_STREQ("extra", query.getColumnName(2));
    EXPECT_EQ(1, query.getColumnIndex("b"));
    EXPECT_TRUE(query.isColumnNull(2));
    EXPECT_THROW(query.getColumn(3), SQLite::Exception);
    query.reset();

    db.exec("DROP VIEW selected");
    db.exec("CREATE VIEW selected AS SELECT b AS only FROM source");
    ASSERT_TRUE(query.executeStep());
    EXPECT_EQ(1, query.getColumnCount());
    EXPECT_STREQ("only", query.getColumnName(0));
    EXPECT_EQ(22, query.getColumn(0).getInt());
    EXPECT_THROW(query.getColumn(1), SQLite::Exception);
    EXPECT_THROW(query.isColumnNull(1), SQLite::Exception);
    EXPECT_THROW(query.getColumnName(1), SQLite::Exception);
    EXPECT_THROW(query.getColumnIndex("b"), SQLite::Exception);
}

TEST(Statement, columnMetadataAfterReprepareWithoutRows)
{
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    db.exec("CREATE TABLE source (a INTEGER, b INTEGER)");
    db.exec("INSERT INTO source VALUES (11, 22)");
    db.exec("CREATE VIEW selected AS SELECT a FROM source");

    SQLite::Statement query(db, "SELECT * FROM selected");
    ASSERT_TRUE(query.executeStep());
    EXPECT_EQ(0, query.getColumnIndex("a"));
    query.reset();

    db.exec("DROP VIEW selected");
    db.exec("CREATE VIEW selected AS SELECT a, b FROM source WHERE 0");
    EXPECT_EQ(SQLITE_DONE, query.tryExecuteStep());
    EXPECT_TRUE(query.isDone());
    EXPECT_FALSE(query.hasRow());
    EXPECT_EQ(2, query.getColumnCount());
    EXPECT_STREQ("b", query.getColumnName(1));
    EXPECT_EQ(1, query.getColumnIndex("b"));
    EXPECT_THROW(query.getColumn(1), SQLite::Exception);
    query.reset();

    db.exec("DROP VIEW selected");
    db.exec("CREATE VIEW selected AS SELECT b AS only FROM source");
    ASSERT_TRUE(query.executeStep());
    EXPECT_EQ(1, query.getColumnCount());
    EXPECT_EQ(22, query.getColumn("only").getInt());
    EXPECT_THROW(query.getColumnIndex("b"), SQLite::Exception);
}

TEST(Statement, reprepareAfterMove)
{
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    db.exec("CREATE TABLE source (a INTEGER, b INTEGER)");
    db.exec("INSERT INTO source VALUES (11, 22)");
    db.exec("CREATE VIEW selected AS SELECT a FROM source");

    SQLite::Statement query(db, "SELECT * FROM selected");
    ASSERT_TRUE(query.executeStep());
    EXPECT_EQ(0, query.getColumnIndex("a"));
    query.reset();

    SQLite::Statement moved(std::move(query));
    EXPECT_EQ(SQLITE_MISUSE, query.tryExecuteStep());

    db.exec("DROP VIEW selected");
    db.exec("CREATE VIEW selected AS SELECT b AS only, a FROM source");
    ASSERT_TRUE(moved.executeStep());
    EXPECT_EQ(2, moved.getColumnCount());
    EXPECT_EQ(22, moved.getColumn("only").getInt());
    EXPECT_EQ(11, moved.getColumn("a").getInt());

    // Move again after the reprepare counter has advanced, then reprepare once more.
    moved.reset();
    SQLite::Statement movedAgain(std::move(moved));
    EXPECT_EQ(SQLITE_MISUSE, moved.tryExecuteStep());
    db.exec("DROP VIEW selected");
    db.exec("CREATE VIEW selected AS SELECT a FROM source");
    ASSERT_TRUE(movedAgain.executeStep());
    EXPECT_EQ(1, movedAgain.getColumnCount());
    EXPECT_EQ(11, movedAgain.getColumn("a").getInt());
    EXPECT_THROW(movedAgain.getColumnIndex("only"), SQLite::Exception);
}

TEST(Statement, getColumnDeclaredType)
{
    // Create a new database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    EXPECT_EQ(0, db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, msg TEXT, value DOUBLE)"));

    SQLite::Statement query(db, "SELECT *, 1 FROM test");

    const std::string decltype0 = query.getColumnDeclaredType(0);
    const std::string decltype1 = query.getColumnDeclaredType(1);
    const std::string decltype2 = query.getColumnDeclaredType(2);
    EXPECT_EQ("INTEGER", decltype0);
    EXPECT_EQ("TEXT", decltype1);
    EXPECT_EQ("DOUBLE", decltype2);

    // The column at index 3 is not a table column.
    EXPECT_THROW(query.getColumnDeclaredType(3), SQLite::Exception);

    // Index out of bounds.
    EXPECT_THROW(query.getColumnDeclaredType(4), SQLite::Exception);

    // Not a select statement.
    SQLite::Statement pragma(db,"PRAGMA compile_options");
    EXPECT_THROW(pragma.getColumnDeclaredType(0), SQLite::Exception);
}

TEST(Statement, getColumns)
{
    struct GetRowTestStruct
    {
        int id;
        std::string msg;
        int integer;
        double real;
        GetRowTestStruct(int _id, std::string _msg, int _integer, double _real)
        : id(_id), msg(_msg), integer(_integer), real(_real)
        {}

        GetRowTestStruct(int _id, const std::string& _msg)
        : id(_id), msg(_msg), integer(-1), real(0.0)
        {}
    };

    // Create a new database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    EXPECT_EQ(SQLite::OK, db.getErrorCode());
    EXPECT_EQ(SQLite::OK, db.getExtendedErrorCode());

    // Create a new table
    EXPECT_EQ(0, db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, msg TEXT, int INTEGER, double REAL)"));
    EXPECT_EQ(SQLite::OK, db.getErrorCode());
    EXPECT_EQ(SQLite::OK, db.getExtendedErrorCode());

    // Create a first row
    EXPECT_EQ(1, db.exec("INSERT INTO test VALUES (NULL, 'first', 123, 0.123)"));
    EXPECT_EQ(1, db.getLastInsertRowid());
    EXPECT_EQ(1, db.getTotalChanges());

    // Compile a SQL query
    SQLite::Statement query(db, "SELECT * FROM test");
    EXPECT_STREQ("SELECT * FROM test", query.getQuery().c_str());
    EXPECT_EQ(4, query.getColumnCount());
    query.executeStep();
    EXPECT_TRUE(query.hasRow());
    EXPECT_FALSE(query.isDone());

    // Get all columns
    auto testStruct = query.getColumns<GetRowTestStruct, 4>();
    EXPECT_EQ(1, testStruct.id);
    EXPECT_EQ("first", testStruct.msg);
    EXPECT_EQ(123, testStruct.integer);
    EXPECT_DOUBLE_EQ(0.123, testStruct.real);

    // Get only the first 2 columns
    auto testStruct2 = query.getColumns<GetRowTestStruct, 2>();
    EXPECT_EQ(1, testStruct2.id);
    EXPECT_EQ("first", testStruct2.msg);
    EXPECT_EQ(-1, testStruct2.integer);
    EXPECT_DOUBLE_EQ(0.0, testStruct2.real);
}

TEST(Statement, getColumnsNullableText)
{
    struct NullableText
    {
        const char* text;
    };

    struct StringText
    {
        std::string text;
    };

    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    ASSERT_EQ(0, db.exec("CREATE TABLE test (value TEXT)"));
    ASSERT_EQ(1, db.exec("INSERT INTO test VALUES (NULL)"));
    ASSERT_EQ(1, db.exec("INSERT INTO test VALUES ('')"));
    ASSERT_EQ(1, db.exec("INSERT INTO test VALUES ('hello')"));

    SQLite::Statement query(db, "SELECT value FROM test ORDER BY rowid");

    ASSERT_TRUE(query.executeStep());
    EXPECT_TRUE(query.getColumn(0).isNull());
    const auto nullRow = query.getColumns<NullableText, 1>();
    EXPECT_EQ(nullptr, nullRow.text);
    const char* nullText = query.getColumn(0);
    EXPECT_EQ(nullptr, nullText);
    EXPECT_STREQ("", query.getColumn(0).getText()); // Keep the safe default.
    EXPECT_EQ(nullptr, query.getColumn(0).getText(nullptr));
    EXPECT_STREQ("[null]", query.getColumn(0).getText("[null]"));
    const std::string nullString = query.getColumn(0);
    EXPECT_TRUE(nullString.empty());
    const std::string_view nullView = query.getColumn(0);
    EXPECT_TRUE(nullView.empty());
    const auto nullStringRow = query.getColumns<StringText, 1>();
    EXPECT_TRUE(nullStringRow.text.empty());

    ASSERT_TRUE(query.executeStep());
    EXPECT_FALSE(query.getColumn(0).isNull());
    const auto emptyRow = query.getColumns<NullableText, 1>();
    ASSERT_NE(nullptr, emptyRow.text);
    EXPECT_STREQ("", emptyRow.text);
    const char* emptyText = query.getColumn(0);
    ASSERT_NE(nullptr, emptyText);
    EXPECT_STREQ("", emptyText);
    const auto emptyStringRow = query.getColumns<StringText, 1>();
    EXPECT_EQ("", emptyStringRow.text);

    ASSERT_TRUE(query.executeStep());
    const auto textRow = query.getColumns<NullableText, 1>();
    ASSERT_NE(nullptr, textRow.text);
    EXPECT_STREQ("hello", textRow.text);
    const char* text = query.getColumn(0);
    ASSERT_NE(nullptr, text);
    EXPECT_STREQ("hello", text);
    const auto textStringRow = query.getColumns<StringText, 1>();
    EXPECT_EQ("hello", textStringRow.text);

    EXPECT_FALSE(query.executeStep());
}

TEST(Statement, rowIteratorTraits)
{
    using Iter = SQLite::Statement::RowIterator;
    using Traits = std::iterator_traits<Iter>;

    static_assert(std::is_same<Traits::iterator_category, std::input_iterator_tag>::value,
                  "RowIterator must be an input iterator");
    static_assert(std::is_same<Traits::value_type, SQLite::Statement>::value,
                  "value_type must be Statement");
    static_assert(std::is_same<Traits::reference, SQLite::Statement&>::value,
                  "reference must be Statement&");
    static_assert(std::is_same<Traits::pointer, SQLite::Statement*>::value,
                  "pointer must be Statement*");
    static_assert(std::is_same<Traits::difference_type, std::ptrdiff_t>::value,
                  "difference_type must be ptrdiff_t");
}

TEST(Statement, rangeBasedFor)
{
    // Create a new database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    EXPECT_EQ(0, db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, msg TEXT, val INTEGER)"));
    EXPECT_EQ(1, db.exec("INSERT INTO test VALUES (1, 'first',  10)"));
    EXPECT_EQ(1, db.exec("INSERT INTO test VALUES (2, 'second', 20)"));
    EXPECT_EQ(1, db.exec("INSERT INTO test VALUES (3, 'third',  30)"));

    // Basic range-based for loop: iterator dereferences to the Statement itself
    SQLite::Statement query(db, "SELECT id, msg, val FROM test ORDER BY id");
    int rowCount = 0;
    for (SQLite::Statement& row : query)
    {
        ++rowCount;
        EXPECT_EQ(rowCount,            row.getColumn(0).getInt());
        EXPECT_EQ(rowCount * 10,       row.getColumn(2).getInt());
    }
    EXPECT_EQ(3, rowCount);

    // Re-iterating the same Statement must reset and start over
    rowCount = 0;
    for (SQLite::Statement& row : query)
    {
        ++rowCount;
        EXPECT_EQ(rowCount, row.getColumn(0).getInt());
    }
    EXPECT_EQ(3, rowCount);
}

TEST(Statement, rangeBasedForEmpty)
{
    // Create a new database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    EXPECT_EQ(0, db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY)"));

    // Empty table: loop body must never execute
    SQLite::Statement query(db, "SELECT * FROM test");
    int rowCount = 0;
    for (SQLite::Statement& row : query)
    {
        (void)row;
        ++rowCount;
    }
    EXPECT_EQ(0, rowCount);
}

TEST(Statement, rangeBasedForWithBind)
{
    // Create a new database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    EXPECT_EQ(0, db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, val INTEGER)"));
    EXPECT_EQ(1, db.exec("INSERT INTO test VALUES (1, 5)"));
    EXPECT_EQ(1, db.exec("INSERT INTO test VALUES (2, 15)"));
    EXPECT_EQ(1, db.exec("INSERT INTO test VALUES (3, 25)"));

    // Only rows with val > 10 should be visited
    SQLite::Statement query(db, "SELECT id, val FROM test WHERE val > ? ORDER BY id");
    query.bind(1, 10);
    int rowCount = 0;
    for (SQLite::Statement& row : query)
    {
        ++rowCount;
        EXPECT_GT(row.getColumn(1).getInt(), 10);
    }
    EXPECT_EQ(2, rowCount);
}

TEST(Statement, rowIteratorDirectUsage)
{
    // Create a new database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    EXPECT_EQ(0, db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, val INTEGER)"));
    EXPECT_EQ(1, db.exec("INSERT INTO test VALUES (1, 10)"));
    EXPECT_EQ(1, db.exec("INSERT INTO test VALUES (2, 20)"));
    EXPECT_EQ(1, db.exec("INSERT INTO test VALUES (3, 30)"));

    SQLite::Statement query(db, "SELECT id, val FROM test ORDER BY id");
    
    // Test direct usage of begin() and end()
    auto it = query.begin();
    auto endIt = query.end();
    
    // Test operator!= (already covered by range-based for, but explicit test for clarity)
    int count = 0;
    while (it != endIt)
    {
        ++count;
        EXPECT_EQ(count, (*it).getColumn(0).getInt());
        ++it;
    }
    EXPECT_EQ(3, count);
    
    // Reset and test post-increment operator
    it = query.begin();
    count = 0;
    while (it != endIt)
    {
        ++count;
        EXPECT_EQ(count, (*it).getColumn(0).getInt());
        it++;
    }
    EXPECT_EQ(3, count);
    
    // Test operator== with end iterator
    it = query.end();
    EXPECT_TRUE(it == endIt);
    EXPECT_FALSE(it != endIt);
    
    // Test operator== and operator!= with end iterator obtained from a different call
    SQLite::Statement query2(db, "SELECT id, val FROM test ORDER BY id");
    auto it2 = query2.end();
    EXPECT_TRUE(it == it2);
    EXPECT_FALSE(it != it2);
    
    // Test operator!= with different statements
    SQLite::Statement query3(db, "SELECT id, val FROM test ORDER BY id");
    auto it3 = query3.begin();
    auto endIt3 = query3.end();
    EXPECT_TRUE(it3 != endIt3);
    EXPECT_FALSE(it3 == endIt3);
    
    // Advance to end and check equality
    while (it3 != endIt3)
        ++it3;
    EXPECT_TRUE(it3 == endIt3);
    EXPECT_FALSE(it3 != endIt3);
}

TEST(Statement, getBindParameterCount)
{
    // Create a new database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    EXPECT_EQ(0, db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, msg TEXT)"));

    SQLite::Statement query(db, "SELECT id, msg FROM test where id = ?");
    EXPECT_EQ(1, query.getBindParameterCount());

    SQLite::Statement query2(db, "SELECT id, msg FROM test where id = ? and msg = ?");
    EXPECT_EQ(2, query2.getBindParameterCount());

    SQLite::Statement query3(db, "SELECT id, msg FROM test");
    EXPECT_EQ(0, query3.getBindParameterCount());
}

TEST(Statement, getChanges)
{
    // Create a new database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    EXPECT_EQ(0, db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, value TEXT)"));

    // A single-row INSERT reports one change
    SQLite::Statement insert(db, "INSERT INTO test VALUES (NULL, 'first')");
    EXPECT_EQ(1, insert.exec());
    EXPECT_EQ(1, insert.getChanges());

    // A second INSERT, executed by reusing the prepared statement, still reports one change
    insert.reset();
    EXPECT_EQ(1, insert.exec());
    EXPECT_EQ(1, insert.getChanges());

    // An UPDATE touching every row reports the number of rows modified
    SQLite::Statement update(db, "UPDATE test SET value = 'updated'");
    EXPECT_EQ(2, update.exec());
    EXPECT_EQ(2, update.getChanges());
}
