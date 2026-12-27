/**
 * @file    load_extension.cpp
 * @ingroup tests
 * @brief   Minimal loadable SQLite extension for testing successful extension loading.
 *
 * Copyright (c) 2012-2026 Sebastien Rombauts (sebastien.rombauts@gmail.com)
 *
 * Distributed under the MIT License (MIT) (See accompanying file LICENSE.txt
 * or copy at http://opensource.org/licenses/MIT)
 */

#include <sqlite3.h>

extern "C"
{
#if defined(_WIN32)
__declspec(dllexport)
#endif
int sqlite3_test_init(sqlite3* apDb, char**, const sqlite3_api_routines* apApi)
{
    return (apDb && apApi) ? SQLITE_OK : SQLITE_ERROR;
}
}
