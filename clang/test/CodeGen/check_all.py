#!/usr/bin/env python3

import os
import subprocess
import sys
from pathlib import Path


CLANG_TESTS = (
    "pp-base.c",
    "pp-init.c",
    "pp-array-tags.c",
    "pp-linked.c",
    "pp-cross-dso-baseline.c",
    "pp-tagged-generalization.c",
    "pp-tagged-create_spec.c",
    "pp-mm.c",
    "pp-mm-tag.c",
    "pp-spec-ptr.c",
    "pp-spec-base-types.c",
    "pp-mm-3d.c",
    "pp-mm-5d.c",
    "pp-compilation.c",
    "pp-shared-main.c",
    "pp-ext-gvinit-linkage.c",
    "pp-mm-default-eq0.c",
    "pp-mm-default-eq0-perimeter.c",
    "pp-typedef.c",
    "pp-pp26.c",
    "pp-guarded-dispatch.c",
    "pp-forward-tags.c",
    "pp-direct-dispatch.c",
)


def main():
    codegen_dir = Path(__file__).resolve().parent
    source_dir = codegen_dir.parents[2]
    build_dir = Path(os.environ.get("BUILD_DIR", source_dir / "build")).resolve()
    bin_dir = build_dir / "bin"
    lit = bin_dir / "llvm-lit"
    for tool in (lit, bin_dir / "clang", bin_dir / "ld.lld", bin_dir / "opt"):
        if not tool.is_file():
            sys.exit(f"PPC test tool not found: {tool}\nBuild it with ./ppc-build.sh first.")

    env = os.environ.copy()
    env["PATH"] = str(bin_dir) + os.pathsep + env.get("PATH", os.defpath)
    tests = [codegen_dir / name for name in CLANG_TESTS]
    tests += [
        source_dir / "llvm/test/Transforms/PPDispatch",
        source_dir / "lld/test/ELF/pp-dispatch-table.s",
    ]
    return subprocess.call(
        [sys.executable, lit, "-sv", *sys.argv[1:], *tests],
        env=env,
    )


if __name__ == "__main__":
    sys.exit(main())
