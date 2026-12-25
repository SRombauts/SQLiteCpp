/**
 * @file    SqlString.h
 * @ingroup SQLiteCpp
 * @brief   Internal validation for length-aware SQL strings.
 *
 * Copyright (c) 2012-2026 Sebastien Rombauts (sebastien.rombauts@gmail.com)
 *
 * Distributed under the MIT License (MIT) (See accompanying file LICENSE.txt
 * or copy at http://opensource.org/licenses/MIT)
 */
#pragma once

#include <SQLiteCpp/Exception.h>

#include <sqlite3.h>
#include <string>

namespace SQLite
{
namespace SqlString
{

static inline bool containsNul(const std::string& aSql) noexcept
{
    return aSql.find('\0') != std::string::npos;
}

static inline const char* checkedCString(const std::string& aSql)
{
    if (containsNul(aSql))
    {
        throw SQLite::Exception("SQL string contains a NUL byte.", SQLITE_MISUSE);
    }
    return aSql.c_str();
}

}  // namespace SqlString
}  // namespace SQLite
