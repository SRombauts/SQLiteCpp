SQLiteC++
---------

[![release](https://img.shields.io/github/release/SRombauts/SQLiteCpp.svg)](https://github.com/SRombauts/SQLiteCpp/releases)
[![license](https://img.shields.io/badge/license-MIT-blue.svg)](https://github.com/SRombauts/SQLiteCpp/blob/master/LICENSE.txt)
[![CMake](https://github.com/SRombauts/SQLiteCpp/actions/workflows/cmake.yml/badge.svg?branch=master)](https://github.com/SRombauts/SQLiteCpp/actions/workflows/cmake.yml "CMake build status")
[![Meson](https://github.com/SRombauts/SQLiteCpp/actions/workflows/meson.yml/badge.svg?branch=master)](https://github.com/SRombauts/SQLiteCpp/actions/workflows/meson.yml "Meson build status")
[![Quality](https://github.com/SRombauts/SQLiteCpp/actions/workflows/quality.yml/badge.svg?branch=master)](https://github.com/SRombauts/SQLiteCpp/actions/workflows/quality.yml "Quality checks")
[![CodeQL](https://github.com/SRombauts/SQLiteCpp/actions/workflows/codeql.yml/badge.svg?branch=master)](https://github.com/SRombauts/SQLiteCpp/actions/workflows/codeql.yml "CodeQL analysis")
[![Coveralls](https://img.shields.io/coveralls/github/SRombauts/SQLiteCpp/master.svg)](https://coveralls.io/github/SRombauts/SQLiteCpp "Coveralls test coverage")
[![Coverity](https://img.shields.io/coverity/scan/14508.svg)](https://scan.coverity.com/projects/srombauts-sqlitecpp "Coverity Scan Build Status")
[![Join the chat at https://gitter.im/SRombauts/SQLiteCpp](https://badges.gitter.im/Join%20Chat.svg)](https://gitter.im/SRombauts/SQLiteCpp?utm_source=badge&utm_medium=badge&utm_campaign=pr-badge&utm_content=badge)

SQLiteC++ (SQLiteCpp) is a lean and easy to use C++ SQLite3 wrapper.

<!--Keywords: sqlite, sqlite3, C, library, wrapper C++-->
<meta name="keywords" content="sqlite, sqlite3, C, library, wrapper C++">

## Supported release lines

| SQLiteCpp | Git branch | C++ | Minimum SQLite | Status |
|-----------|------------|-----|----------------|--------|
| 4.x | [`master`][master-branch] | C++17 | 3.38.0 | Active development |
| 3.x | [`sqlitecpp-3.x`][3.x-branch] | C++11\* | 3.8.7 | Maintenance and bug fixes |

\* Some optional headers require C++14.

[master-branch]: https://github.com/SRombauts/SQLiteCpp/tree/master
[3.x-branch]: https://github.com/SRombauts/SQLiteCpp/tree/sqlitecpp-3.x

## About SQLiteC++:

SQLiteC++ offers an encapsulation around the native C APIs of SQLite,
with a few intuitive and well documented C++ classes.

### License:

Copyright (c) 2012-2026 Sébastien Rombauts (sebastien.rombauts@gmail.com)

Distributed under the MIT License (MIT) (See accompanying file LICENSE.txt
or copy at http://opensource.org/licenses/MIT)

#### Note on redistribution of SQLite source files

As stated by the MIT License, you are welcome to reuse, modify, and redistribute the SQLiteCpp source code
the way you want it to, be it a git submodule, a subdirectory, or a selection of some source files.

I would love a mention in your README, a web link to the SQLite repository, and a mention of the author,
but none of those are mandatory.

### About SQLite underlying library:

SQLite is a library that implements a serverless transactional SQL database engine.
It is the most widely deployed SQL database engine in the world.
All of the code and documentation in SQLite has been dedicated to the public domain by the authors.
[http://www.sqlite.org/about.html](http://www.sqlite.org/about.html)

### The goals of SQLiteC++ are:

- to offer the best of the existing simple C++ SQLite wrappers
- to be elegantly written with modern C++17 design, STL, exceptions and RAII idiom
- to keep dependencies to a minimum (C++17 STL and SQLite3)
- to be portable
- to be light and fast

- to be thread-safe only as much as SQLite "Multi-thread" mode (see below)
- to have a good unit test coverage
- to use API names sticking with those of the SQLite library
- to be well documented with Doxygen tags, and with some good examples
- to be well maintained
- to use a permissive MIT license, similar to BSD or Boost, for proprietary/commercial usage

It is designed using the Resource Acquisition Is Initialization (RAII) idiom
(see [http://en.wikipedia.org/wiki/Resource_Acquisition_Is_Initialization](http://en.wikipedia.org/wiki/Resource_Acquisition_Is_Initialization)),
and throwing exceptions in case of SQLite errors (except in destructors,
where assert() are used instead).
Each SQLiteC++ object must be constructed with a valid SQLite database connection,
and then is always valid until destroyed.

### Supported platforms:

The platform and compiler requirements below describe `master` (SQLiteCpp 4.x).

The continuous integration builds and tests on:

- Ubuntu 22.04 and 24.04, plus the current Ubuntu GitHub Actions runner
- the current Windows GitHub Actions runner, plus Visual Studio 2022 Release builds for Win32/x86 with shared
  and static libraries
- the minimum MSVC toolset, VS2017 15.9 / v141, installed on the Windows 2022 runner
- the current macOS GitHub Actions runner

The build matrices cover GCC, Clang, AppleClang, MinGW, and MSVC. The library requires C++17,
and the CMake compatibility workflow also exercises C++20.

The `std::filesystem::path` constructor is enabled automatically based on the target and header availability.
The `SQLITECPP_DISABLE_STD_FILESYSTEM` option has been removed in 4.x. Older or customized standard libraries
may still require additional linker flags (e.g. `-lstdc++fs` with GCC 8) or fail to provide usable filesystem
support even when the header exists. Use a supported toolchain or SQLiteCpp 3.x in the latter case.

### Dependencies

- CMake 3.16 or newer when using the CMake build
- a C++17-capable compiler and standard library
- Visual Studio 2017 15.9 (MSVC 19.16 / v141 toolset 14.16) or newer when using MSVC
- exception support (the class Exception inherits from std::runtime_error)
- the SQLite library (3.38.0 minimum, released 2022-02-22), either by linking to it dynamically or statically
  (install the libsqlite3-dev package under Debian/Ubuntu/Mint Linux, or sqlite3-devel under openSUSE),
  or by adding its source file in your project code base (source code provided in src/sqlite3 for Windows),
  with the `SQLITE_ENABLE_COLUMN_METADATA` macro defined (see http://www.sqlite.org/compile.html#enable_column_metadata).

## Getting started
### Building example and unit-tests:

Use git to clone the repository. Then init and update submodule "googletest".

```Shell
git clone https://github.com/SRombauts/SQLiteCpp.git
cd SQLiteCpp
git submodule init
git submodule update
```

#### CMake and tests
A CMake configuration file is also provided for multi-platform support and testing.

Typical generic build for MS Visual Studio under Windows (from [build.bat](build.bat)):

```Batchfile
mkdir build
cd build

cmake ..        # cmake .. -G "Visual Studio 16 2019"    # for Visual Studio 2019
@REM Generate a Visual Studio solution for latest version found
cmake -DSQLITECPP_BUILD_EXAMPLES=ON -DSQLITECPP_BUILD_TESTS=ON ..

@REM Build default configuration (ie 'Debug')
cmake --build .

@REM Build and run tests
ctest --output-on-failure
```

Generating the Linux Makefile, building in Debug and executing the tests (from [build.sh](build.sh)):

```Shell
mkdir Debug
cd Debug

# Generate a Makefile for GCC (or Clang, depanding on CC/CXX envvar)
cmake -DSQLITECPP_BUILD_EXAMPLES=ON -DSQLITECPP_BUILD_TESTS=ON ..

# Build (ie 'make')
cmake --build .

# Build and run unit-tests (ie 'make test')
ctest --output-on-failure
```

#### Building with meson

You can build SQLiteCpp with [meson](https://mesonbuild.com/) using the provided meson project.

you can install meson using pip: `pip install meson` however you may need to install ninja and other dependencies depending on your platform as an compiler toolchain

Arch Linux:

```sh
# install clang (compiler toolchain) and ninja (recommended build system)
sudo pacman -Syu clang ninja
# install python and pip (required for meson)
sudo pacman -Syu python python-pip
# install meson
pip install meson
```

Ubuntu:

```sh
# install gcc(compiler toolchain) and ninja (recommended build system)
sudo apt install build-essential ninja-build
# install python and pip (required for meson)
sudo apt install python3 python3-pip
# install meson
pip install meson
```

openSUSE:

```sh
# install gcc(compiler toolchain) and ninja (recommended build system)
sudo zypper install -y gcc gcc-c++ ninja
# install meson
sudo zypper install -y meson
```

for example you can build the library using the default options with:

```sh
# setup the build directory
meson setup builddir
# build sqlitecpp
meson compile -C builddir
```

or if you wish to build with tests and examples:

```sh
# setup the build directory with tests and examples enabled
meson setup builddir -DSQLITECPP_BUILD_TESTS=true -DSQLITECPP_BUILD_EXAMPLES=true
# build sqlitecpp
meson compile -C builddir
```

### Installation

Starting with SQLiteCpp 4.0, CMake and Meson both use the lowercase library basename
`sqlitecpp`. When linking by filename or with `-l`, use the new lowercase name (`-lsqlitecpp`).
The CMake package and target names remain `SQLiteCpp`.

CMake installs `sqlitecpp.pc` alongside the CMake package. To link an application against
a static installation, use `xargs` to preserve spaces in paths escaped by `pkg-config`.

```sh
flags=$(pkg-config --cflags --libs --static sqlitecpp) &&
    printf '%s\n' "$flags" | xargs c++ -std=c++17 main.cpp
```

Omit `--static` for a shared installation. For a custom prefix, add the installation's
`lib/pkgconfig` directory (or its multiarch equivalent) to `PKG_CONFIG_PATH`.
For a shared installation, the SQLiteCpp and SQLite library directories must also be on the
runtime loader's search path.
Relative installation directories support `cmake --install --prefix`; absolute
`CMAKE_INSTALL_LIBDIR` or `CMAKE_INSTALL_INCLUDEDIR` paths remain fixed.
If the pkg-config directory contains spaces, the installed file records the prefix
used at install time. Reinstall with `cmake --install --prefix` to change it.
With an absolute library directory, use the configured installation prefix.
For external SQLite or SQLCipher, the corresponding `sqlite3.pc` or `sqlcipher.pc`
must also be available to pkg-config and describe the selected dependency.
When supplying a custom `SQLite::SQLite3` target with `SQLITECPP_FIND_SQLITE=OFF`
and `SQLITECPP_INTERNAL_SQLITE=OFF`, SQLiteCpp does not install a pkg-config file.

To use this wrapper, you need to add the SQLiteC++ source files from the src/ directory
in your project code base, and compile/link against the sqlite library.

The easiest way to do this is to add the wrapper as a library.
The "CMakeLists.txt" file defining the static library is provided in the root directory,
so you simply have to add_subdirectory(SQLiteCpp) to you main CMakeLists.txt
and link to the "SQLiteCpp" wrapper library.

Example for Linux:
```cmake
add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/thirdparty/SQLiteCpp)

add_executable(main src/main.cpp)
target_link_libraries(main
  SQLiteCpp
  sqlite3
  pthread
  dl
  )
```
Thus this SQLiteCpp repository can be directly used as a Git submodule.
See the [SQLiteCpp_Example](https://github.com/SRombauts/SQLiteCpp_Example) side repository for a standalone "from scratch" example.

Under Debian/Ubuntu/Mint Linux, you can install the libsqlite3-dev package if you don't want to use the embedded sqlite3 library.
Under openSUSE, the equivalent package is sqlite3-devel.

### Installing SQLiteCpp (vcpkg)

Alternatively, you can build and install SQLiteCpp using [vcpkg](https://github.com/Microsoft/vcpkg/) dependency manager:

```bash or powershell
git clone https://github.com/Microsoft/vcpkg.git
cd vcpkg
./bootstrap-vcpkg.sh
./vcpkg integrate install
./vcpkg install sqlitecpp
```

The SQLiteCpp port in vcpkg is kept up to date by Microsoft team members and community contributors. If the version is out of date, please [create an issue or pull request](https://github.com/Microsoft/vcpkg) on the vcpkg repository.


#### Using SQLiteCpp on a system-wide installation

If you installed this package to your system, a `SQLiteCppConfig.cmake` file will be generated & installed to your system.
This file lets you link against the SQLiteCpp library for use in your Cmake project.

Here's an example of using this in your CMakeLists.txt
```cmake
# You can optionally define a minimum version in this call
find_package(SQLiteCpp REQUIRED)
# For this example, lets say you created an target with add_executable (or add_library) called "my_target"
# You can optionally declare PUBLIC or PRIVATE linkage here, depending on your needs.
target_link_libraries(my_target PRIVATE SQLiteCpp)
```

#### Using SQLiteCpp as subproject in meson

please check the examples in the examples folder for usage of SQLiteCpp as a subproject in meson, as for the wrap file you can use the one provided in the subprojects folder called `SQLiteCpp.wrap`

> keep in mind that even that this wrap should be up to date, it is recommended to check the latest version of SQLiteCpp and update the wrap file accordingly

#### System SQLiteCpp support under meson

additionally meson can detect and use the bundled sqlitecpp library included on your system if available, for example with vcpkg you would need to set the `PKG_CONFIG_PATH` environment variable to the vcpkg directory before running meson setup, and if applies the corresponding `PKG-CONFIG` executable to the path.

#### Building the Doxygen/html documentation

Make sure you have Dogygen installed and configure CMake using the `SQLITECPP_RUN_DOXYGEN=ON` flag:

```
cmake -DSQLITECPP_RUN_DOXYGEN=ON   <MORE ARGUMENTS_HERE>
```

and then execute the `SQLiteCpp_doxygen` target (or build all targets, see above).
The documentation will be generated in the 'doc' subfolder of the source tree.

#### CMake options

  * For more options on customizing the build, see the [CMakeLists.txt](https://github.com/SRombauts/SQLiteCpp/blob/master/CMakeLists.txt) file.

#### Troubleshooting

Under Linux, if you get multiple linker errors like "undefined reference to sqlite3_xxx",
it's that you lack the "sqlite3" library: install the libsqlite3-dev package.

If you get a single linker error "Column.cpp: undefined reference to sqlite3_column_origin_name",
it's that your "sqlite3" library was not compiled with
the `SQLITE_ENABLE_COLUMN_METADATA` macro defined (see [http://www.sqlite.org/compile.html#enable_column_metadata](http://www.sqlite.org/compile.html#enable_column_metadata)).
You can:
 - either recompile the sqlite3 library provided by your distribution yourself (seek help online)
 - or turn off the `option(SQLITE_ENABLE_COLUMN_METADATA "Enable Column::getColumnOriginName(). Require support from sqlite3 library." ON)` in [CMakeFiles.txt](CMakeFiles.txt) (or other build system scripts)
 - or turn on the `option(SQLITECPP_INTERNAL_SQLITE "Add the internal SQLite3 source to the project." ON)` in [CMakeFiles.txt](CMakeFiles.txt)

### AI Coding Assistance

SQLiteCpp includes instructions for AI coding assistants:
- [`AGENTS.md`](AGENTS.md): base custom instructions for all tasks
- [`.claude/skills/`](.claude/skills/): specialized skills for focused topics and workflows

These files help AI assistants understand SQLiteCpp's coding standards, architecture, and best practices.

### Continuous Integration

GitHub Actions builds and tests the CMake and Meson configurations on Linux, Windows, and macOS.
Separate workflows run AddressSanitizer, UndefinedBehaviorSanitizer, cppcheck, CodeQL, coverage, and Coverity Scan.
The CMake workflow also runs Visual Studio 2022 Release builds for Win32/x86 with shared and static libraries.

Detailed results can be seen online:
 - [GitHub Actions](https://github.com/SRombauts/SQLiteCpp/actions)

### Thread-safety

SQLite supports three modes of thread safety, as describe in "SQLite And Multiple Threads":
see [http://www.sqlite.org/threadsafe.html](http://www.sqlite.org/threadsafe.html)

This SQLiteC++ wrapper does no add any locks (no mutexes) nor any other thread-safety mechanism
above the SQLite library itself, by design, for lightness and speed.

Thus, SQLiteC++ naturally supports the "Multi Thread" mode of SQLite:
"In this mode, SQLite can be safely used by multiple threads
provided that no single database connection is used simultaneously in two or more threads."

But SQLiteC++ does not support the fully thread-safe "Serialized" mode of SQLite,
because of the way it shares the underlying SQLite precompiled statement
in a custom shared pointer (See the inner class "Statement::Ptr").

### Valgrind memcheck

Run valgrind to search for memory leaks in your application, the SQLiteCpp wrapper, or the sqlite3 library.
Execute the following command under Unix like OS (Linux, MacOS or WSL2/Ubuntu under Windows Subsystem for Linux):

```Shell
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes --verbose build/SQLiteCpp_example1
```

or uncoment the line at the end of [build.sh](build.sh)

## Examples

### Using `std::string_view` (C++17)

Binding a string view copies exactly its bytes, even if the view is not null-terminated.
`std::string` values convert implicitly to `std::string_view`. A null C-string pointer binds
SQL NULL; empty strings and empty views bind empty TEXT.
For named bindings, parameter names still need to be null-terminated.

```C++
SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
db.exec("CREATE TABLE messages (value TEXT)");

const std::string source = "prefix:hello:suffix";
const std::string_view part(source.data() + 7, 5); // "hello", without a terminator

SQLite::Statement insert(db, "INSERT INTO messages (value) VALUES (?)");
insert.bind(1, part); // SQLite copies the five bytes
insert.exec();

SQLite::Statement query(db, "SELECT value FROM messages");
if (query.executeStep())
{
    const std::string_view value = query.getColumn(0).getStringView();
    // Use value while the row is active, or copy it before stepping/resetting.
}
```

`bindNoCopy()` avoids the copy, but the backing data must stay valid and unchanged
until the binding is replaced or cleared, or the underlying statement is finalized.
Calling `reset()` does not release that binding. `bindNoCopy()` rejects temporary `std::string`
values, but it cannot detect views or pointers to expired storage.
The view returned by `getStringView()` also
borrows SQLite-owned memory; copy it if it must outlive the current row.

Since 4.0, the `const std::string&` value overloads of `bind()` and `bindNoCopy()` are removed.
Ordinary string arguments still work; callers taking pointers to those overloads must use the
`std::string_view` signature instead. Custom types convertible only to `std::string` need an
explicit conversion. Rebuild consumers against the new ABI.

### Owning and borrowing column values

`Column::getString()` and `getOptional<std::string>()` return owning copies.
For non-NULL columns, `getStringView()`, `getText(nullptr)`, and
`getOptional<std::string_view>()` return non-owning views or pointers into
SQLite-managed buffers. These avoid copies, but the data may be invalidated by
column type conversions or by stepping, resetting, or finalizing the statement.

`std::optional<T>` only preserves SQL NULL; it does not make `T` owning.
This is similar to Rust's borrowed `&str` versus owned `String`, except C++
does not enforce borrowing lifetimes at compile time. Use an owning type when
the value must outlive the current SQLite result.

### The first sample demonstrates how to query a database and get results:

```C++
try
{
    // Open a database file
    SQLite::Database    db("example.db3");

    // Compile a SQL query, containing one parameter (index 1)
    SQLite::Statement   query(db, "SELECT * FROM test WHERE size > ?");

    // Bind the integer value 6 to the first parameter of the SQL query
    query.bind(1, 6);

    // Loop to execute the query step by step, to get rows of result
    while (query.executeStep())
    {
        // Demonstrate how to get some typed column value
        int         id      = query.getColumn(0);
        const char* value   = query.getColumn(1);
        int         size    = query.getColumn(2);

        std::cout << "row: " << id << ", " << (value ? value : "<NULL>") << ", " << size << std::endl;
    }
}
catch (std::exception& e)
{
    std::cout << "exception: " << e.what() << std::endl;
}
```

The `const char*` conversion returns `nullptr` for SQL `NULL`, so check the pointer before streaming it.
The pointer refers to the current row; copy the text if it must outlive the row.

`Statement` also provides a `RowIterator`, so the loop above can be written as a range-based `for`:

```C++
for (auto&& row : query)
{
    int         id      = row.getColumn(0);
    const char* value   = row.getColumn(1);
    int         size    = row.getColumn(2);

    std::cout << "row: " << id << ", " << (value ? value : "<NULL>") << ", " << size << std::endl;
}
```

### The second sample shows how to manage a transaction:

```C++
try
{
    SQLite::Database    db("transaction.db3", SQLite::OPEN_READWRITE|SQLite::OPEN_CREATE);

    db.exec("DROP TABLE IF EXISTS test");

    // Begin transaction
    SQLite::Transaction transaction(db);

    db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, value TEXT)");

    int nb = db.exec("INSERT INTO test VALUES (NULL, \"test\")");
    std::cout << "INSERT INTO test VALUES (NULL, \"test\")\", returned " << nb << std::endl;

    // Commit transaction
    transaction.commit();
}
catch (std::exception& e)
{
    std::cout << "exception: " << e.what() << std::endl;
}
```

### The third sample shows how to manage a prepared statement with a transaction:

```C++
try
{
    SQLite::Database    db("test.db3", SQLite::OPEN_READWRITE|SQLite::OPEN_CREATE);

    db.exec("DROP TABLE IF EXISTS test");

    db.exec("CREATE TABLE test (value INTEGER)");

    // Begin transaction
    SQLite::Transaction transaction(db);

    // Prepare query
    SQLite::Statement query {db, "INSERT INTO test (value) VALUES (?)"};

    // Collection to save in database
    std::vector<int> values{1, 2, 3};

    for (const auto& v: values)
    {
      query.bind(1, v);
      query.exec();
      query.reset();
    }

    // Commit transaction
    transaction.commit();
}
catch (std::exception& e)
{
  std::cout << "exception: " << e.what() << std::endl;
}
```

### How to handle assertion in SQLiteC++:
Exceptions shall not be used in destructors, so SQLiteC++ uses SQLITECPP_ASSERT() to check for errors in destructors.
If you don't want assert() to be called, you have to enable and define an assert handler as shown below,
and by setting the flag SQLITECPP_ENABLE_ASSERT_HANDLER when compiling the lib.

```C++
#ifdef SQLITECPP_ENABLE_ASSERT_HANDLER
namespace SQLite
{
/// definition of the assertion handler enabled when SQLITECPP_ENABLE_ASSERT_HANDLER is defined in the project (CMakeList.txt)
void assertion_failed(const char* apFile, const int apLine, const char* apFunc, const char* apExpr, const char* apMsg)
{
    // Print a message to the standard error output stream, and abort the program.
    std::cerr << apFile << ":" << apLine << ":" << " error: assertion failed (" << apExpr << ") in " << apFunc << "() with message \"" << apMsg << "\"\n";
    std::abort();
}
}
#endif
```

## How to contribute
### GitHub website
The most efficient way to help and contribute to this wrapper project is to
use the tools provided by GitHub:
- please fill bug reports and feature requests here: [https://github.com/SRombauts/SQLiteCpp/issues](https://github.com/SRombauts/SQLiteCpp/issues)
- fork the repository, make some small changes and submit them with pull-request

### Contact
You can also email me directly, I will try to answer questions and requests whenever I get the time for it.

### Coding Style Guidelines
The source code use the CamelCase naming style variant where:
- type names (class, struct, typedef, enums...) begin with a capital letter
- files (.cpp/.h) are named like the class they contain
- function and variable names begin with a lower case letter
- member variables begin with a 'm', function arguments begin with a 'a', booleans with a 'b', pointers with a 'p'
- each file, class, method and member variable is documented using Doxygen tags
- braces on their own line
See also [http://www.appinf.com/download/CppCodingStyleGuide.pdf](http://www.appinf.com/download/CppCodingStyleGuide.pdf) for good guidelines

## See also - Some other simple C++ SQLite wrappers:

See bellow a short comparison of other wrappers done at the time of writing:
 - [sqdbcpp](http://code.google.com/p/sqdbcpp/): RAII design, simple, no dependencies, UTF-8/UTF-16, new BSD license
 - [sqlite3cc](http://ed.am/dev/sqlite3cc): uses boost, modern design, LPGPL
 - [sqlite3pp](https://github.com/iwongu/sqlite3pp): modern design inspired by boost, MIT License
 - [SQLite++](http://sqlitepp.berlios.de/): uses boost build system, Boost License 1.0
 - [CppSQLite](http://www.codeproject.com/Articles/6343/CppSQLite-C-Wrapper-for-SQLite/): famous Code Project but old design, BSD License
 - [easySQLite](http://code.google.com/p/easysqlite/): manages table as structured objects, complex
 - [sqlite_modern_cpp](https://github.com/keramer/sqlite_modern_cpp): modern C++11, all in one file, MIT license
 - [sqlite_orm](https://github.com/fnc12/sqlite_orm): modern C++14, header only all in one file, no raw string queries, BSD-3 license
