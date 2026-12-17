#!/bin/bash

set -euo pipefail

source_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
build_dir=${1:-"$source_dir/build-docker"}
if (($#)); then
    shift
fi
mkdir -p -- "$build_dir"
build_dir=$(cd -- "$build_dir" && pwd)

docker run --rm \
    --user "$(id -u):$(id -g)" \
    -e HOME=/tmp \
    -e CMAKE_BUILD_PARALLEL_LEVEL \
    --mount "type=bind,src=$source_dir,dst=/src,readonly" \
    --mount "type=bind,src=$build_dir,dst=/build" \
    --entrypoint bash llvm-builder /src/ppc-build.sh /build "$@"
