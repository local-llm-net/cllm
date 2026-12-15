#!/bin/bash
# Host-side unit tests for CLLM components
set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "${SCRIPT_DIR}/../.." && pwd)"
SRC_DIR="${PROJECT_ROOT}/src"
INCLUDE_DIR="${PROJECT_ROOT}/include"
BUILD_DIR="${PROJECT_ROOT}/build"

echo "Building host-side allocator test..."
mkdir -p "${BUILD_DIR}"

gcc \
    -I"${INCLUDE_DIR}" \
    -fno-builtin-malloc -fno-builtin-free -fno-builtin-realloc -fno-builtin-memcpy \
    "${SCRIPT_DIR}/test_allocator.c" \
    "${SRC_DIR}/allocator.c" \
    "${SRC_DIR}/string.c" \
    -o "${BUILD_DIR}/test_allocator"

echo "Running allocator tests..."
"${BUILD_DIR}/test_allocator"

# snprintf is built with -fno-builtin so GCC cannot fold the calls using
# host libc semantics. It is also run as a 32-bit binary when a 32-bit libc
# is available (gcc-multilib), since the kernel itself is built with -m32.
echo "Building host-side snprintf test..."
gcc \
    -I"${INCLUDE_DIR}" \
    -fno-builtin \
    "${SCRIPT_DIR}/test_snprintf.c" \
    "${SRC_DIR}/string.c" \
    -o "${BUILD_DIR}/test_snprintf"

echo "Running snprintf tests..."
"${BUILD_DIR}/test_snprintf"

if gcc -m32 \
    -I"${INCLUDE_DIR}" \
    -fno-builtin \
    "${SCRIPT_DIR}/test_snprintf.c" \
    "${SRC_DIR}/string.c" \
    -o "${BUILD_DIR}/test_snprintf32" 2>/dev/null; then
    echo "Running snprintf tests (32-bit)..."
    "${BUILD_DIR}/test_snprintf32"
else
    echo "Skipping 32-bit snprintf tests (no 32-bit libc; install gcc-multilib)"
fi

echo "Building host-side HTTP parser test..."
gcc \
    -I"${INCLUDE_DIR}" \
    -fno-builtin \
    "${SCRIPT_DIR}/test_http.c" \
    "${SRC_DIR}/http.c" \
    "${SRC_DIR}/string.c" \
    -o "${BUILD_DIR}/test_http"

echo "Running HTTP parser tests..."
"${BUILD_DIR}/test_http"

echo "Host tests passed."

echo "Building host-side JSON test..."
gcc \
    -Wall -Wextra \
    -fno-builtin \
    -iquote "${INCLUDE_DIR}" \
    "${SCRIPT_DIR}/test_json.c" \
    "${SRC_DIR}/json.c" \
    "${SRC_DIR}/string.c" \
    -o "${BUILD_DIR}/test_json"

echo "Running JSON tests..."
"${BUILD_DIR}/test_json"