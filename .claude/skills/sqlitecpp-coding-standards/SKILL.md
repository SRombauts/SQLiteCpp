---
name: sqlitecpp-coding-standards
description: SQLiteCpp coding standards and API rules for core edits, public headers, style, and Doxygen.
---

# SQLiteCpp Coding Standards

## Non-negotiables
- RAII only: acquire in constructors, release in destructors.
- Never throw in destructors; use best-effort cleanup for runtime failures.
- C++17 is the project minimum. Do not require C++20 without an explicit baseline change.
- Public API headers must not include `sqlite3.h`.
- Follow Include What You Use in headers and source files, including tests and examples. Include the declaring
  header for each directly used type, function or macro instead of relying on incidental transitive includes.
- Remove unused includes; prefer forward declarations when a complete type is not needed. Keep intentionally
  re-exported umbrella headers and headers needed by inline/template code or supported build options.
- Preserve existing includes that make public return types complete. If an API only forward-declares a return
  type, include its definition at the call site (e.g. `Column.h` for `Statement::getColumn()`).
- Check public headers in otherwise empty translation units, with relevant optional features enabled and disabled.
  Treat automated IWYU suggestions as candidates; review portability and downstream compatibility before applying them.
- Public API must use `SQLITECPP_API` from `SQLiteCppExport.h`.
- One `Database`/`Statement`/`Column` per thread.

## Error handling
- Throw `SQLite::Exception` for errors in throwing APIs.
- Use `tryExec()`, `tryExecuteStep()`, `tryReset()` for error codes.
- Prefer non-throwing cleanup APIs in destructors. Reserve `SQLITECPP_ASSERT()` for programming invariants,
  not recoverable SQLite errors such as automatic transaction rollback.

## Documentation and style
- Doxygen required for public API (`@brief`, `@param`, `@return`, `@throw`).
- ASCII only, 4 spaces, Allman braces, max 120 chars, LF line endings, final newline.
- LF line endings are enforced repo-wide by `.gitattributes` (`* text=auto eol=lf`), matching
  `.editorconfig` (`end_of_line = lf`); never commit CRLF. Run `git add --renormalize .` if a file drifts.
- Use `#pragma once` in headers.

## Naming conventions
- Types: PascalCase (`Database`, `Statement`).
- Functions/vars: camelCase (`executeStep()`, `getColumn()`).
- Members: `m` prefix (`mDatabase`).
- Args: `a` prefix (`aDatabase`).
- Booleans: `b`/`mb` prefix (`bExists`, `mbDone`).
- Pointers: `p`/`mp` prefix (`pValue`, `mpSQLite`).
