#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="${ROOT}/build/gdb"
cmake -S "${ROOT}" -B "${BUILD}" -DCMAKE_BUILD_TYPE=Debug -DCOMPANION_BUILD_TESTS=ON
cmake --build "${BUILD}" --target test_c_parser
gdb -batch -x "${ROOT}/tools/gdb/parser_crc.gdb" --args "${BUILD}/test_c_parser" \
  --gtest_filter=Crc.CheckValue
