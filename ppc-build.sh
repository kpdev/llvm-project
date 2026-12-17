#!/usr/bin/env bash
set -euo pipefail

configure_only=false
if [[ ${1:-} == --configure-only ]]; then
  configure_only=true
  shift
fi

source_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
build_dir=${1:-"$source_dir/build"}
if (($#)); then
  shift
fi

cmake -G Ninja -S "$source_dir/llvm" -B "$build_dir" \
  -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
  -DBUILD_SHARED_LIBS=ON \
  '-DLLVM_ENABLE_PROJECTS=clang;lld' \
  -DLLVM_TARGETS_TO_BUILD=X86 \
  -DLLVM_ENABLE_ASSERTIONS=ON \
  -DLLVM_INCLUDE_TESTS=ON \
  -DCLANG_INCLUDE_TESTS=ON \
  -DLLVM_OPTIMIZED_TABLEGEN=ON \
  "$@"

if [[ $configure_only == false ]]; then
  cmake --build "$build_dir" \
    --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-2}" \
    --target clang lld opt FileCheck count not llvm-config llvm-mc llvm-readelf llvm-readobj
fi
