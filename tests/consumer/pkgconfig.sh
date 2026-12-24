#!/usr/bin/env bash
# Build and run the column metadata consumer against an installed pkg-config file.
set -euo pipefail

export PKG_CONFIG_PATH="$1${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
consumer=$2
shift 2

flags=$(pkg-config "$@" --cflags --libs sqlitecpp)
# Parse the escaped paths emitted by pkg-config without evaluating shell code.
xargs "${CXX:-c++}" -std=c++17 -DSQLITECPP_EXPECT_COLUMN_METADATA=1 tests/consumer/column_metadata.cpp \
    -o "$consumer" <<< "$flags"
LD_LIBRARY_PATH="$(pkg-config --variable=libdir sqlitecpp)${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" "$consumer"
