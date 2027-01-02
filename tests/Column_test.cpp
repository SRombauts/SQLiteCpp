/**
 * @file    Column_test.cpp
 * @ingroup tests
 * @brief   Test of a SQLiteCpp Column.
 *
 * Copyright (c) 2012-2026 Sebastien Rombauts (sebastien.rombauts@gmail.com)
 *
 * Distributed under the MIT License (MIT) (See accompanying file LICENSE.txt
 * or copy at http://opensource.org/licenses/MIT)
 */

#include <SQLiteCpp/Database.h>
#include <SQLiteCpp/Statement.h>
#include <SQLiteCpp/Column.h>
#include <SQLiteCpp/Exception.h>

#include <gtest/gtest.h>

#include <memory>
#include <sstream>
#include <stddef.h>
#include <stdint.h>
#include <string>
#include <string.h>
#include <string_view>


TEST(Column, getOptional)
{
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    ASSERT_EQ(0, db.exec("CREATE TABLE test (number INTEGER, amount REAL, text TEXT, data BLOB)"));
    ASSERT_EQ(1, db.exec("INSERT INTO test VALUES (NULL, NULL, NULL, NULL)"));
    ASSERT_EQ(1, db.exec("INSERT INTO test VALUES (0, 0.0, '', X'')"));
    ASSERT_EQ(1, db.exec("INSERT INTO test VALUES (42, 1.5, 'A' || char(0) || 'B', X'410042')"));

    // Read each SQLite result column through only one conversion path.
    SQLite::Statement query(db,
        "SELECT number, number, amount, text, text, data, data FROM test ORDER BY rowid");

    ASSERT_TRUE(query.executeStep());
    EXPECT_FALSE(query.getColumn(0).getOptional<int>().has_value());
    EXPECT_FALSE(query.getColumn(1).getOptional<int64_t>().has_value());
    EXPECT_FALSE(query.getColumn(2).getOptional<double>().has_value());
    EXPECT_FALSE(query.getColumn(3).getOptional<std::string>().has_value());
    EXPECT_FALSE(query.getColumn(4).getOptional<std::string_view>().has_value());
    EXPECT_FALSE(query.getColumn(5).getOptional<std::string>().has_value());
    EXPECT_FALSE(query.getColumn(6).getOptional<const void*>().has_value());

    ASSERT_TRUE(query.executeStep());
    const auto zero = query.getColumn(0).getOptional<int>();
    ASSERT_TRUE(zero.has_value());
    EXPECT_EQ(0, *zero);
    const auto zeroReal = query.getColumn(2).getOptional<double>();
    ASSERT_TRUE(zeroReal.has_value());
    EXPECT_DOUBLE_EQ(0.0, *zeroReal);
    const auto emptyText = query.getColumn(3).getOptional<std::string>();
    ASSERT_TRUE(emptyText.has_value());
    EXPECT_TRUE(emptyText->empty());
    const auto emptyPointer = query.getColumn(4).getOptional<const char*>();
    ASSERT_TRUE(emptyPointer.has_value());
    ASSERT_NE(nullptr, *emptyPointer);
    EXPECT_STREQ("", *emptyPointer);
    const auto emptyBlob = query.getColumn(5).getOptional<std::string_view>();
    ASSERT_TRUE(emptyBlob.has_value());
    EXPECT_TRUE(emptyBlob->empty());
    const auto emptyBlobPointer = query.getColumn(6).getOptional<const void*>();
    ASSERT_TRUE(emptyBlobPointer.has_value());
    EXPECT_EQ(nullptr, *emptyBlobPointer);

    ASSERT_TRUE(query.executeStep());
    const auto number = query.getColumn(1).getOptional<int64_t>();
    ASSERT_TRUE(number.has_value());
    EXPECT_EQ(42, *number);
    const auto amount = query.getColumn(2).getOptional<double>();
    ASSERT_TRUE(amount.has_value());
    EXPECT_DOUBLE_EQ(1.5, *amount);
    const std::string embedded({'A', char(0), 'B'});
    const auto text = query.getColumn(3).getOptional<std::string>();
    ASSERT_TRUE(text.has_value());
    EXPECT_EQ(embedded, *text);
    const auto textView = query.getColumn(4).getOptional<std::string_view>();
    ASSERT_TRUE(textView.has_value());
    EXPECT_EQ(std::string_view(embedded), *textView);
    const auto blob = query.getColumn(5).getOptional<std::string>();
    ASSERT_TRUE(blob.has_value());
    EXPECT_EQ(embedded, *blob);
    const auto blobView = query.getColumn(6).getOptional<std::string_view>();
    ASSERT_TRUE(blobView.has_value());
    EXPECT_EQ(std::string_view(embedded), *blobView);

    EXPECT_FALSE(query.executeStep());
}


TEST(Column, typeConstantsAsCaseLabels)
{
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    SQLite::Statement query(db, "SELECT 42, 1.5, 'text', X'1234', NULL");

    ASSERT_TRUE(query.executeStep());
    ASSERT_EQ(5, query.getColumnCount());

    // Each label must be a constant expression, and each code must match SQLite's runtime type.
    for (int i = 0; i < query.getColumnCount(); ++i)
    {
        switch (query.getColumn(i).getType())
        {
            case SQLite::INTEGER:
                EXPECT_EQ(0, i);
                break;
            case SQLite::FLOAT:
                EXPECT_EQ(1, i);
                break;
            case SQLite::TEXT:
                EXPECT_EQ(2, i);
                break;
            case SQLite::BLOB:
                EXPECT_EQ(3, i);
                break;
            case SQLite::Null:
                EXPECT_EQ(4, i);
                break;
            default:
                FAIL() << "Unexpected type for column " << i;
        }
    }
}


static void test_column_basis(bool utf16)
{
    // Create a new database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE|SQLite::OPEN_CREATE);
    EXPECT_EQ(SQLite::OK, db.getErrorCode());
    EXPECT_EQ(SQLite::OK, db.getExtendedErrorCode());

    if (utf16)
    {
        EXPECT_EQ(0, db.exec("PRAGMA encoding = 'UTF-16';"));
    }

    // Create a new table
    EXPECT_EQ(0, db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, msg TEXT, int INTEGER, double REAL, binary BLOB, empty TEXT)"));
    EXPECT_TRUE(db.tableExists("test"));
    EXPECT_TRUE(db.tableExists(std::string("test")));
    EXPECT_EQ(0, db.getLastInsertRowid());

    // Create a first row (autoid: 1) with all kind of data and a null value
    SQLite::Statement   insert(db, "INSERT INTO test VALUES (NULL, 'first', -123, 0.123, ?, NULL)");
    // Bind the blob value to the first parameter of the SQL query
    const char  buffer[] = {'b', 'l', '\0', 'b'}; // "bl\0b" : 4 char, with a null byte inside
    const int   size = sizeof(buffer); // size = 4
    const void* blob = &buffer;
    insert.bind(1, blob, size);
    // Execute the one-step query to insert the row
    EXPECT_EQ(1, insert.exec());
    EXPECT_EQ(1, db.getLastInsertRowid());
    EXPECT_EQ(1, db.getChanges());
    EXPECT_EQ(1, db.getTotalChanges());

    EXPECT_THROW(insert.exec(), SQLite::Exception); // exec() shall throw as it needs to be reseted

    // Compile a SQL query
    SQLite::Statement   query(db, "SELECT * FROM test");
    EXPECT_STREQ("SELECT * FROM test", query.getQuery().c_str());
    EXPECT_EQ(6, query.getColumnCount ());
    query.executeStep();
    EXPECT_TRUE (query.hasRow());
    EXPECT_FALSE(query.isDone());

    // validates every variant of cast operators, and conversions of types
    {
        const int64_t       id1     = query.getColumn(0); // operator int64_t()
        const int32_t       id2     = query.getColumn(0); // operator int32_t()
        const int           id3     = query.getColumn(0); // operator int32_t()
        const int16_t       id4     = query.getColumn(0); // operator int32_t()
        const short         id5     = query.getColumn(0); // operator int32_t()
        const int8_t        id6     = query.getColumn(0); // operator int32_t()
        const char          id7     = query.getColumn(0); // operator int32_t()
        const unsigned int  uint1   = query.getColumn(0); // operator unsigned int()
        const uint32_t      uint2   = query.getColumn(0); // operator unsigned int()
        const unsigned char uint3   = query.getColumn(0); // operator unsigned char()
        const unsigned short uint4  = query.getColumn(0); // operator unsigned short()
        const char*         ptxt    = query.getColumn(1); // operator const char*()
        const std::string   msg     = query.getColumn(1); // operator std::string()
        const std::string_view sv   = query.getColumn(1); // operator std::string_view()
        const int           integer = query.getColumn(2); // operator int()
        const double        real    = query.getColumn(3); // operator double()
        const void*         pblob   = query.getColumn(4); // operator void*()
        const std::string   sblob   = query.getColumn(4); // operator std::string()
        const std::string_view svblob = query.getColumn(4); // operator std::string_view()
        const void*         pempty  = query.getColumn(5); // operator void*()
        const std::string_view svempty = query.getColumn(5); // operator std::string_view()
        EXPECT_EQ(1,            id1);
        EXPECT_EQ(1,            id2);
        EXPECT_EQ(1,            id3);
        EXPECT_EQ(1,            id4);
        EXPECT_EQ(1,            id5);
        EXPECT_EQ(1,            id6);
        EXPECT_EQ(1,            id7);
        EXPECT_EQ(1U,           uint1);
        EXPECT_EQ(1U,           uint2);
        EXPECT_EQ(1U,           uint3);
        EXPECT_EQ(1U,           uint4);
        EXPECT_STREQ("first",   ptxt);
        EXPECT_EQ("first",      msg);
        EXPECT_EQ("first",      sv);
        EXPECT_EQ(-123,         integer);
        EXPECT_DOUBLE_EQ(0.123, real);
        EXPECT_EQ(0,            memcmp("bl\0b", pblob, size));
        EXPECT_EQ((size_t)size, sblob.size());
        EXPECT_EQ(0,            memcmp("bl\0b", &sblob[0], size));
        EXPECT_EQ(0,            memcmp("bl\0b", svblob.data(), size));
        EXPECT_EQ(NULL,         pempty);
        EXPECT_EQ("",           svempty);
    }

    query.reset();
    query.executeStep();

    // validates every variant of explicit getters
    {
        int64_t             id      = query.getColumn(0).getInt64();
        const unsigned int  uint1   = query.getColumn(0).getUInt();
        const uint32_t      uint2   = query.getColumn(0).getUInt();
        const std::string_view sv   = query.getColumn(1).getStringView();
        const std::string   msg1    = query.getColumn(1).getString();
        const char*         ptxt    = query.getColumn(1).getText();
        const std::string   msg2    = query.getColumn(1).getText();
        const int           integer = query.getColumn(2).getInt();
        const double        real    = query.getColumn(3).getDouble();
        const void*         pblob   = query.getColumn(4).getBlob();
        const std::string   sblob   = query.getColumn(4).getString();
        const std::string_view svblob = query.getColumn(4).getStringView();
        const std::string_view svempty = query.getColumn(5).getStringView();
        EXPECT_EQ(1,            id);
        EXPECT_EQ(1U,           uint1);
        EXPECT_EQ(1U,           uint2);
        EXPECT_STREQ("first",   ptxt);
        EXPECT_EQ("first",      sv);
        EXPECT_EQ("first",      msg1);
        EXPECT_EQ("first",      msg2);
        EXPECT_EQ(-123,         integer);
        EXPECT_DOUBLE_EQ(0.123, real);
        EXPECT_EQ(0,            memcmp("bl\0b", pblob, 4));
        EXPECT_EQ(0,            memcmp("bl\0b", &sblob[0], 4));
        EXPECT_EQ(0,            memcmp("bl\0b", svblob.data(), 4));
        EXPECT_EQ("",           svempty);
    }

    // Validate getBytes(), getType(), isInteger(), isNull()...
    EXPECT_EQ(SQLite::INTEGER,  query.getColumn(0).getType());
    EXPECT_EQ(true,             query.getColumn(0).isInteger());
    EXPECT_EQ(false,            query.getColumn(0).isFloat());
    EXPECT_EQ(false,            query.getColumn(0).isText());
    EXPECT_EQ(false,            query.getColumn(0).isBlob());
    EXPECT_EQ(false,            query.getColumn(0).isNull());
    EXPECT_STREQ("1",           query.getColumn(0).getText());  // convert to TEXT via text func
    EXPECT_EQ(1,                query.getColumn(0).getBytes()); // size of the string "1" without the null terminator
    EXPECT_EQ(SQLite::TEXT,     query.getColumn(1).getType());
    EXPECT_EQ(false,            query.getColumn(1).isInteger());
    EXPECT_EQ(false,            query.getColumn(1).isFloat());
    EXPECT_EQ(true,             query.getColumn(1).isText());
    EXPECT_EQ(false,            query.getColumn(1).isBlob());
    EXPECT_EQ(false,            query.getColumn(1).isNull());
    EXPECT_STREQ("first",       query.getColumn(1).getString().c_str());  // convert to TEXT via string func
    EXPECT_EQ(5,                query.getColumn(1).getBytes()); // size of the string "first"
    EXPECT_EQ(SQLite::INTEGER,  query.getColumn(2).getType());
    EXPECT_EQ(true,             query.getColumn(2).isInteger());
    EXPECT_EQ(false,            query.getColumn(2).isFloat());
    EXPECT_EQ(false,            query.getColumn(2).isText());
    EXPECT_EQ(false,            query.getColumn(2).isBlob());
    EXPECT_EQ(false,            query.getColumn(2).isNull());
    EXPECT_STREQ("-123",        query.getColumn(2).getText());  // convert to string
    EXPECT_EQ(4,                query.getColumn(2).getBytes()); // size of the string "-123"
    EXPECT_EQ(SQLite::FLOAT,    query.getColumn(3).getType());
    EXPECT_EQ(false,            query.getColumn(3).isInteger());
    EXPECT_EQ(true,             query.getColumn(3).isFloat());
    EXPECT_EQ(false,            query.getColumn(3).isText());
    EXPECT_EQ(false,            query.getColumn(3).isBlob());
    EXPECT_EQ(false,            query.getColumn(3).isNull());
    EXPECT_STREQ("0.123",       query.getColumn(3).getText());  // convert to string
    EXPECT_EQ(5,                query.getColumn(3).getBytes()); // size of the string "0.123"
    EXPECT_EQ(SQLite::BLOB,     query.getColumn(4).getType());
    EXPECT_EQ(false,            query.getColumn(4).isInteger());
    EXPECT_EQ(false,            query.getColumn(4).isFloat());
    EXPECT_EQ(false,            query.getColumn(4).isText());
    EXPECT_EQ(true,             query.getColumn(4).isBlob());
    EXPECT_EQ(false,            query.getColumn(4).isNull());
    EXPECT_EQ(4,                query.getColumn(4).getBytes()); // size of the blob "bl\0b" with the null char
    EXPECT_EQ(SQLite::Null,     query.getColumn(5).getType());
    EXPECT_EQ(false,            query.getColumn(5).isInteger());
    EXPECT_EQ(false,            query.getColumn(5).isFloat());
    EXPECT_EQ(false,            query.getColumn(5).isText());
    EXPECT_EQ(false,            query.getColumn(5).isBlob());
    EXPECT_EQ(true,             query.getColumn(5).isNull());
    EXPECT_STREQ("",            query.getColumn(5).getText());  // convert to string
    EXPECT_EQ(0,                query.getColumn(5).getBytes()); // size of the string "" without the null terminator

    query.reset();
    query.executeStep();

    // Use intermediate Column objects (this is not the recommended way to use the API)
    {
        const SQLite::Column id = query.getColumn(0);
        EXPECT_EQ(1, id.getInt64());
        const SQLite::Column msg = query.getColumn(1);
        EXPECT_EQ("first", msg.getString());
        const SQLite::Column integer = query.getColumn(2);
        EXPECT_EQ(-123, integer.getInt());
        const SQLite::Column dbl = query.getColumn(3);
        EXPECT_DOUBLE_EQ(0.123, dbl.getDouble());
    }
}

TEST(Column, basis)
{
    test_column_basis(false);
}

TEST(Column, basis16)
{
    test_column_basis(true);
}


// Verify the actual SQLite storage types and byte lengths, including in UTF-16 databases.
static void test_string_view_values(bool utf16)
{
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    if (utf16)
    {
        EXPECT_EQ(0, db.exec("PRAGMA encoding = 'UTF-16'"));
    }

    EXPECT_EQ(0, db.exec("CREATE TABLE test (plain TEXT, embedded TEXT, data BLOB, nullval BLOB,"
                         " emptyblob BLOB, emptytext TEXT)"));
    SQLite::Statement insert(db, "INSERT INTO test VALUES (?, ?, ?, NULL, x'', '')");
    const std::string utf8 = "caf\xC3\xA9";
    const char embedded[] = {'A', '\0', 'B'};

    insert.bind(1, std::string_view(utf8));
    insert.bind(2, std::string_view(embedded, sizeof(embedded)));
    insert.bind(3, embedded, static_cast<int>(sizeof(embedded))); // Bind as a real BLOB.
    EXPECT_EQ(1, insert.exec());

    SQLite::Statement query(db, "SELECT * FROM test");
    ASSERT_TRUE(query.executeStep());

    EXPECT_TRUE(query.getColumn(0).isText());
    EXPECT_EQ(utf8, query.getColumn(0).getStringView());

    EXPECT_TRUE(query.getColumn(1).isText());
    EXPECT_EQ(std::string_view(embedded, sizeof(embedded)), query.getColumn(1).getStringView());

    EXPECT_TRUE(query.getColumn(2).isBlob());
    EXPECT_EQ(std::string_view(embedded, sizeof(embedded)), query.getColumn(2).getStringView());

    EXPECT_TRUE(query.getColumn(3).isNull());
    EXPECT_TRUE(query.getColumn(3).getStringView().empty());

    EXPECT_TRUE(query.getColumn(4).isBlob());
    EXPECT_TRUE(query.getColumn(4).getStringView().empty());

    EXPECT_TRUE(query.getColumn(5).isText());
    EXPECT_TRUE(query.getColumn(5).getStringView().empty());
}

TEST(Column, stringViewValues)
{
    test_string_view_values(false);
}

TEST(Column, stringViewValues16)
{
    test_string_view_values(true);
}

TEST(Column, getName)
{
    // Create a new database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE|SQLite::OPEN_CREATE);
    EXPECT_EQ(0, db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, msg TEXT)"));
    EXPECT_EQ(1, db.exec("INSERT INTO test VALUES (NULL, 'first')"));

    // Compile a SQL query, using the "id" column name as-is, but aliasing the "msg" column with new name "value"
    SQLite::Statement   query(db, "SELECT id, msg as value FROM test");
    query.executeStep();

    // Show how to get the aliased names of the result columns.
    const std::string name0 = query.getColumn(0).getName();
    const std::string name1 = query.getColumn(1).getName();
    EXPECT_EQ("id",     name0);
    EXPECT_EQ("value",  name1);

#ifdef SQLITE_ENABLE_COLUMN_METADATA
    // Show how to get origin names of the table columns from which theses result columns come from.
    // Requires the SQLITE_ENABLE_COLUMN_METADATA preprocessor macro to be
    // also defined at compile times of the SQLite library itself.
    const std::string oname0 = query.getColumn(0).getOriginName();
    const std::string oname1 = query.getColumn(1).getOriginName();
    EXPECT_EQ("id",     oname0);
    EXPECT_EQ("msg",    oname1);
#endif
}

#ifdef SQLITE_ENABLE_COLUMN_METADATA
TEST(Column, getTableName)
{
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    db.exec("CREATE TABLE source (id INTEGER)");
    db.exec("INSERT INTO source VALUES (1)");
    SQLite::Statement query(db, "SELECT id AS item, id + 1 FROM source AS s");
    ASSERT_TRUE(query.executeStep());
    EXPECT_STREQ("source", query.getColumn(0).getTableName());
    EXPECT_EQ(nullptr, query.getColumn(1).getTableName());

    // A Column shares ownership of the prepared statement, including its metadata.
    const SQLite::Column retained = db.execAndGet("SELECT id FROM source");
    EXPECT_STREQ("source", retained.getTableName());
    EXPECT_EQ(1, retained.getInt());
}
#endif

TEST(Column, stream)
{
    // Create a new database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE|SQLite::OPEN_CREATE);
    EXPECT_EQ(0, db.exec("CREATE TABLE test (msg TEXT)"));
    SQLite::Statement insert(db, "INSERT INTO test VALUES (?)");

    // content to test
    const char str_[] = "stringwith\0embedded";
    std::string str(str_, sizeof(str_)-1);

    insert.bind(1, str);
    // Execute the one-step query to insert the row
    EXPECT_EQ(1, insert.exec());
    EXPECT_EQ(1, db.getChanges());
    EXPECT_EQ(1, db.getTotalChanges());

    SQLite::Statement query(db, "SELECT * FROM test");
    query.executeStep();
    std::stringstream ss;
    ss << query.getColumn(0);
    std::string content = ss.str();
    EXPECT_EQ(content, str);
}

// COL-01 probe: try to break operator<< with multibyte UTF-8 TEXT.
// Bytes are written with \x escapes so the test does not depend on the source file encoding.
TEST(Column, streamUtf8Text)
{
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE|SQLite::OPEN_CREATE);
    EXPECT_EQ(0, db.exec("CREATE TABLE test (msg TEXT)"));
    SQLite::Statement insert(db, "INSERT INTO test VALUES (?)");

    const std::string utf8 =
        "caf\xC3\xA9"               // cafe with e-acute (U+00E9)
        " \xE4\xB8\x96\xE7\x95\x8C"  // CJK "world" (U+4E16 U+754C)
        " \xF0\x9F\x98\x80";         // grinning face emoji (U+1F600)

    insert.bind(1, utf8);
    EXPECT_EQ(1, insert.exec());

    SQLite::Statement query(db, "SELECT msg FROM test");
    ASSERT_TRUE(query.executeStep());

    std::stringstream ss;
    ss << query.getColumn(0);
    const std::string streamed = ss.str();

    // operator<< must reproduce the exact UTF-8 byte sequence and agree with getString()
    EXPECT_EQ(streamed.size(), utf8.size());
    EXPECT_EQ(streamed, utf8);
    EXPECT_EQ(streamed, query.getColumn(0).getString());
}

// COL-01 probe: multibyte UTF-8 TEXT on both sides of an embedded NUL byte.
TEST(Column, streamUtf8EmbeddedNul)
{
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE|SQLite::OPEN_CREATE);
    EXPECT_EQ(0, db.exec("CREATE TABLE test (msg TEXT)"));
    SQLite::Statement insert(db, "INSERT INTO test VALUES (?)");

    const char raw[] = "caf\xC3\xA9\x00\xF0\x9F\x98\x80"; // "cafe" + NUL + emoji
    const std::string utf8(raw, sizeof(raw) - 1);         // keep the embedded NUL, drop the literal terminator

    insert.bind(1, utf8);
    EXPECT_EQ(1, insert.exec());

    SQLite::Statement query(db, "SELECT msg FROM test");
    ASSERT_TRUE(query.executeStep());

    std::stringstream ss;
    ss << query.getColumn(0);
    const std::string streamed = ss.str();

    EXPECT_EQ(streamed.size(), utf8.size());
    EXPECT_EQ(streamed, utf8);
}

// COL-01 probe: the same UTF-8 bytes stored as a BLOB (the case the review flags).
TEST(Column, streamUtf8Blob)
{
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE|SQLite::OPEN_CREATE);
    EXPECT_EQ(0, db.exec("CREATE TABLE test (data BLOB)"));
    SQLite::Statement insert(db, "INSERT INTO test VALUES (?)");

    const std::string utf8 =
        "caf\xC3\xA9"
        " \xE4\xB8\x96\xE7\x95\x8C"
        " \xF0\x9F\x98\x80";

    insert.bind(1, utf8.data(), static_cast<int>(utf8.size())); // store as a BLOB
    EXPECT_EQ(1, insert.exec());

    SQLite::Statement query(db, "SELECT data FROM test");
    ASSERT_TRUE(query.executeStep());
    EXPECT_TRUE(query.getColumn(0).isBlob());

    std::stringstream ss;
    ss << query.getColumn(0);
    const std::string streamed = ss.str();

    EXPECT_EQ(streamed.size(), utf8.size());
    EXPECT_EQ(streamed, utf8);
    EXPECT_EQ(streamed, query.getColumn(0).getString());
}

TEST(Column, shared_ptr)
{
    // Create a new database
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE|SQLite::OPEN_CREATE);
    EXPECT_EQ(0, db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, msg TEXT)"));
    EXPECT_EQ(1, db.exec("INSERT INTO test VALUES (42, 'fortytwo')"));
    const char* query_str = "SELECT id, msg FROM test";

    std::unique_ptr<SQLite::Statement> query{ new SQLite::Statement(db, query_str) };
    query->executeStep();
    
    auto column0 = query->getColumn(0);
    auto column1 = query->getColumn(1);
    query.reset();

    EXPECT_EQ(42, column0.getInt());
    EXPECT_STREQ("fortytwo", column1.getText());

    query.reset(new SQLite::Statement(db, query_str));
    query->executeStep();
    column0 = query->getColumn(0);
    EXPECT_EQ(true, column0.isInteger());
    query->executeStep(); // query is done
    
    // Undefined behavior
    // auto x = column0.getInt();

    query.reset();

    // Undefined behavior
    // auto x = column0.getInt();
    // bool isInt = column0.isInteger();

    EXPECT_STREQ("id", column0.getName());
}

TEST(Column, invalidStatementPtr)
{
    // Constructing a Column from a null (destroyed) statement pointer must throw
    const SQLite::Statement::TStatementPtr nullStmtPtr;
    EXPECT_THROW(SQLite::Column column(nullStmtPtr, 0), SQLite::Exception);
}
