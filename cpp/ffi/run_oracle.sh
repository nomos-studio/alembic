#!/usr/bin/env bash
# SPDX-License-Identifier: EPL-2.0
# Thesis II.5 spectral oracle: compile the Faust (I.5) scanned string + the C++
# kernel (II), run both with an identical pluck, and FFT-compare. Exits 0 on PASS.
#
# Requires: faust (+ its architecture headers) and a C++17 compiler.
set -euo pipefail
cd "$(dirname "$0")"

FAUST_INC="$(faust --includedir)"
BUILD="$(mktemp -d)"
trap 'rm -rf "$BUILD"' EXIT

echo "[oracle] generating Faust class from oracle.dsp (Thesis I.5)..."
faust -lang cpp -cn SsnFaust oracle.dsp -o "$BUILD/oracle_faust.hpp"

echo "[oracle] building harness + C++ kernel (Thesis II)..."
c++ -std=c++17 -O2 -I"$FAUST_INC" -I"$BUILD" \
    oracle_main.cpp scanned_string_ffi.cpp -o "$BUILD/oracle"

echo "[oracle] running..."
"$BUILD/oracle"
