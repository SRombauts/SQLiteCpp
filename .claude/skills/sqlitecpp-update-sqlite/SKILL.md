---
name: sqlitecpp-update-sqlite
description: >-
  How to update the bundled SQLite3 amalgamation (sqlite3/sqlite3.c and sqlite3.h), the Meson
  wrap, README.md, and CHANGELOG.md. Use when upgrading SQLite, refreshing the vendored
  amalgamation, or bumping the sqlite3 wrap.
---

# Updating SQLite3

CMake uses the vendored SQLite amalgamation under `sqlite3/` by default. Meson prefers a suitable
system SQLite and uses WrapDB as a fallback.

Update the amalgamation and the Meson wrap independently, in separate PRs. Prefer matching versions
for SQLiteCpp releases when available, but do not delay an update or release solely for synchronization.
Do not maintain a custom wrap just to match versions.

## Bundled amalgamation update

Use a dedicated branch named `update-sqlite-X.Y.Z` (for example `update-sqlite-3.52.2`).

## 1. Download the amalgamation
Get `sqlite-amalgamation-NNNNNNN.zip` from the [SQLite download page](https://www.sqlite.org/download.html).
`NNNNNNN` encodes the version with two digits per component: `3.51.3` is `3510300`.

## 2. Replace the vendored files
Extract and overwrite, verbatim, with the files from the zip:
- `sqlite3/sqlite3.c`
- `sqlite3/sqlite3.h`

Do not hand-edit them. Build-time feature flags (`SQLITE_OMIT_LOAD_EXTENSION`,
`SQLITE_ENABLE_COLUMN_METADATA`, and the rest in [[sqlitecpp-sqlite-flags]]) are passed as compile
definitions, never by patching the amalgamation.

## 3. Update `sqlite3/README.md`
- The amalgamation line: filename, version, and release date, e.g.
  `"sqlite3.c" and "sqlite3.h" files from sqlite-amalgamation-3510300.zip (SQLite 3.51.3 2026-03-13)`
- The copyright year, if the year has rolled over.

## 4. Update the copyright year
Bump the year in `sqlite3/CMakeLists.txt` if it changed (it tracks the same `2012-<year>` range).

## Meson wrap update

Use a dedicated branch named `update-meson-sqlite-X.Y.Z`.

1. Check the published SQLite versions in [WrapDB](https://github.com/mesonbuild/wrapdb/blob/master/releases.json).
   Select the latest published `sqlite3_X.Y.Z-N` release, not an unreleased change on WrapDB master.
2. From the [WrapDB releases](https://github.com/mesonbuild/wrapdb/releases), retrieve the release's
   `sqlite3.wrap` asset. Alternatively use `meson wrap update sqlite3` and verify the resulting version.
   Do not copy the repository's development wrap, which references local patch files.
3. If the published wrap cannot be retrieved, verify both archive SHA-256 digests and filenames
   against the release assets before updating the existing wrap fields. Do not guess hashes.
4. Review the diff, including the source URL and fallback URL, patch URL, hashes, version and
   dependency mapping. Leave the amalgamation and `sqlite3/README.md` unchanged.
5. In a fresh checkout/build directory, force the SQLite fallback (see [[sqlitecpp-build-meson]]),
   confirm Meson resolved the expected SQLite version, then compile and run the tests. A successful
   system-SQLite build alone does not validate the wrap.

## Build, test, and record
- For the amalgamation, build and run the CMake tests (see [[sqlitecpp-build-cmake]]).
  For the wrap, follow the forced-fallback procedure above. Run the normal CI matrix for either PR.
- Update `CHANGELOG.md` under Unreleased / Changed following [[sqlitecpp-workflow]] conventions,
  in a separate final commit after opening the PR:
  - Amalgamation: `- Update bundled SQLite from A.B.C to X.Y.Z (YYYY-MM-DD) (#NNN)`.
  - Wrap: `- Update Meson SQLite wrap from A.B.C-N to X.Y.Z-N (#NNN)`.

The SQLite version bump is independent of the SQLiteCpp version. Bumping the SQLiteCpp version and
tagging are the release process: see [[sqlitecpp-release]].
