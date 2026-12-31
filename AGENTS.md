# SQLiteCpp AI Agents Custom Instructions

## Project Overview
- SQLiteCpp is a C++17 RAII wrapper around SQLite3 C APIs
- Minimal dependencies: C++17 STL + SQLite3
- Cross-platform: Windows, Linux, macOS
- Thread-safe at SQLite multi-thread level

## Maintaining This Documentation

**IMPORTANT:** When the user explains how to do something, corrects your behavior, or points out errors:
1. **Update AGENTS.md** for universal SQLiteCpp constraints and best practices, or to correct guidance in this file.
2. **Update skills** for task-specific guidance (build, testing, documentation, etc.), or to correct and extend
   skill content.

**Goal:** Keep this documentation accurate and comprehensive so future sessions benefit from corrections and
clarifications.

Treat changes to AGENTS.md and skills as documentation maintenance. Commit them separately from implementation,
tests, and CI changes, even when the same task prompts both kinds of work.

## Issue and Pull Request Workflow

- **Create:** Assign every new issue and PR to `SRombauts`; apply relevant existing labels and a milestone when
  appropriate. After setting assignee and milestone, set new issues to **Todo** with a milestone, otherwise **Backlog**.
- **Replan:** When reopening or deferring an issue, or changing a milestone on an open issue in **Backlog** or **Todo**,
  set **Todo** with a milestone, otherwise **Backlog**.
- **Start:** Before starting investigation or implementation of an issue, set **In progress**.
- **Link:** Use `Fix #NNN` in PR descriptions only for fully resolving PRs targeting the default branch. For other PRs,
  use `Refs #NNN`; avoid manual development links that would close an issue prematurely.
- **Review:** With draft PRs only, keep **In progress**; set **In review** when an implementation PR is ready for review
  (manually for non-closing references). Return to **In progress** if work continues and no implementation PR is ready.
- **Finish:** Set **Done** only when fully resolved; prefer automatic closure on merge into the default branch.
  Close abandoned issues as **Not planned** and duplicates as **Duplicate**, identifying the original issue.
- **Verify:** Prefer GitHub's automatic transitions; verify the native issue status and set it manually if needed via
  the status menu or REST API (`gh api --method PATCH repos/SRombauts/SQLiteCpp/issues/NNN -f 'status=In progress'`).
  Report any status you cannot set or verify; do not substitute labels.

## Core Non-Negotiables (MUST Follow)

1. **RAII only**: Acquire resources in constructors, release in destructors
2. **Never throw in destructors**: Use best-effort cleanup for runtime failures
3. **C++17 minimum**: do not require C++20 without an explicit baseline change
   - C++11/C++14 compatibility is not maintained on the C++17 baseline; remove redundant language guards.
   - Add checks for optional newer features only when needed, preferring `__cpp_*` or `__cpp_lib_*` macros.
     Language mode alone does not establish feature availability.
   - Keep exported API and class definitions consistent between library and consumer compilation modes.
4. **Public API isolation**: Headers must NOT include sqlite3.h
5. **Export macros**: Public API must use `SQLITECPP_API` from SQLiteCppExport.h
6. **Threading constraint**: One Database/Statement/Column per thread
7. **Tests required**: New functionality must have tests in tests/
8. **Portability**: Code must work on Windows, Linux, and macOS
9. **Const correctness**: Use `const` for methods that don't modify object state, `const&` for read-only parameters
10. **Include what you use**: Every header and source, including tests and examples, must directly include the
    declarations it uses and omit unused includes. Prefer forward declarations where a complete type is not
    needed. Preserve intentional umbrella exports and existing return type completeness.
    When a by-value return type is forward-declared, callers using the result must include its definition
    (e.g. `Column.h` for `Statement::getColumn()`).

## Test Coverage
Use coverage to identify untested behavior and decide whether a test would add confidence.
Preserve useful features and sound designs when some paths are impractical to test.
Avoid code changes or coverage exclusions whose only purpose is reaching a coverage target.

## Error Handling
- Throw `SQLite::Exception` for errors in throwing APIs
- Use `tryExec()`, `tryExecuteStep()`, `tryReset()` for error codes
- In destructors, prefer non-throwing cleanup APIs. Do not assert on recoverable SQLite errors;
  reserve `SQLITECPP_ASSERT()` for programming invariants.

## Code Style
- 4 spaces (no tabs)
- Allman braces style
- LF line endings (Unix style)
- Final newline at end of file
- `#pragma once` in headers

## Naming Conventions

| Element | Convention | Example |
|---------|------------|---------|
| Types | PascalCase | `Database`, `Statement`, `TransactionBehavior` |
| Functions/vars | camelCase | `executeStep()`, `getColumn()`, `getErrorCode()` |
| Member variables | `m` prefix | `mDatabase`, `mQuery`, `mStmt` |
| Function arguments | `a` prefix | `aDatabase`, `aQuery`, `aFilename` |
| Boolean variables | `b`/`mb` prefix | `bExists`, `mbDone`, `mbReadOnly` |
| Pointer variables | `p`/`mp` prefix | `pValue`, `mpSQLite`, `mpStmt` |
| Constants | ALL_CAPS | `OPEN_READONLY`, `SQLITE_OK` |

## Documentation Requirements
- Doxygen required for all public API
- ASCII only in code and comments
- Max 120 characters per line

## Build System Compatibility
- SQLiteCpp 4.x requires SQLite 3.38.0 or newer, whether bundled or provided externally.
  A compile-time check rejects older SQLite headers; CMake and Meson also check discovered dependency versions.
- The MSVC minimum is Visual Studio 2017 15.9 (MSVC 19.16 / v141 toolset 14.16).
  Keep its explicit build-system diagnostics and dedicated CI coverage aligned. Assert the actual
  compiler version and exercise required library facilities so CI cannot silently use a newer toolset.
- Explicit compiler minimum checks can provide useful diagnostics for unsupported toolchains.
  Do not assume a C++ standard requirement makes those checks redundant; verify the build tool's
  behavior for old compilers before removing a check.
- Minimum build-tool versions are deliberate baselines, not permanent compatibility promises.
- Raising the minimum CMake version is acceptable when it materially simplifies maintenance,
  enables cleaner modern CMake, or makes external contributions easier.
- Choose a new minimum deliberately and update the configuration, documentation, and CI together.
  Changing a version requires at least a minimum version update, not just a patch.
- CI should exercise the declared minimum version rather than only current CMake releases.

## Repository Structure
```
include/SQLiteCpp/    # Public headers
src/                  # Implementation files
tests/                # Unit tests (*_test.cpp)
sqlite3/              # Bundled SQLite3 source
examples/             # Example applications
```

## Key Classes
- `Database`: Connection management and database operations
- `Statement`: Prepared statement execution
- `Column`: Result column access
- `Exception`: Error handling

## Use skills for task guidance
Skills live under `.claude/skills/`. Load the relevant skill(s) based on the task:
- `sqlitecpp-coding-standards`: core library edits, public API rules, style and naming.
- `sqlitecpp-workflow`: add methods/classes, tests, build file updates, changelog.
- `sqlitecpp-git-branching`: branch creation and naming rules.
- `sqlitecpp-build-cmake`: CMake builds, options, tests.
- `sqlitecpp-build-meson`: Meson builds, options, tests.
- `sqlitecpp-ci-workflows`: CI config updates and build matrices.
- `sqlitecpp-doxygen-guide`: Doxygen standards and public API documentation.
- `sqlitecpp-testing-practices`: GoogleTest patterns and test structure.
- `sqlitecpp-troubleshooting`: compiler/linker/build issues.
- `sqlitecpp-sqlite-flags`: SQLite/SQLiteCpp feature flags.
- `sqlitecpp-update-sqlite`: updating the bundled SQLite3 amalgamation and the Meson wrap.
- `sqlitecpp-release`: how to release (version bump, CHANGELOG finalization, tagging).
- `windows-shell-commands`: Windows PowerShell vs Bash tool usage and safe multi-line arguments
  (commit messages, PR bodies); use before running git/gh with multi-line or quoted text.
- `humanizer`: Remove signs of AI-generated writing from text.
