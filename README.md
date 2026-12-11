
Проект компилятора языка С с поддержкой процедурно-параметрического расширения

Описание процедурно-параметрического подхода: https://www.mais-journal.ru/jour/article/view/1766

Проект с тестами сравнения производительности данного подхода с другими: https://gitverse.ru/kpdev/multimethod-benchmarks

Проект с описанием паттернов программирования для процедурно-параметрического подхода: https://github.com/kreofil/evo-situations/

-----------------------------------

# The LLVM Compiler Infrastructure

[![OpenSSF Scorecard](https://api.securityscorecards.dev/projects/github.com/llvm/llvm-project/badge)](https://securityscorecards.dev/viewer/?uri=github.com/llvm/llvm-project)
[![OpenSSF Best Practices](https://www.bestpractices.dev/projects/8273/badge)](https://www.bestpractices.dev/projects/8273)
[![libc++](https://github.com/llvm/llvm-project/actions/workflows/libcxx-build-and-test.yaml/badge.svg?branch=main&event=schedule)](https://github.com/llvm/llvm-project/actions/workflows/libcxx-build-and-test.yaml?query=event%3Aschedule)

Welcome to the LLVM project!

This repository contains the source code for LLVM, a toolkit for the
construction of highly optimized compilers, optimizers, and run-time
environments.

The LLVM project has multiple components. The core of the project is
itself called "LLVM". This contains all of the tools, libraries, and header
files needed to process intermediate representations and convert them into
object files. Tools include an assembler, disassembler, bitcode analyzer, and
bitcode optimizer.

C-like languages use the [Clang](https://clang.llvm.org/) frontend. This
component compiles C, C++, Objective-C, and Objective-C++ code into LLVM bitcode
-- and from there into object files, using LLVM.

Other components include:
the [libc++ C++ standard library](https://libcxx.llvm.org),
the [LLD linker](https://lld.llvm.org), and more.

## Getting the Source Code and Building LLVM

Consult the
[Getting Started with LLVM](https://llvm.org/docs/GettingStarted.html#getting-the-source-code-and-building-llvm)
page for information on building and running LLVM.

For information on how to contribute to the LLVM project, please take a look at
the [Contributing to LLVM](https://llvm.org/docs/Contributing.html) guide.

## Getting in touch

Join the [LLVM Discourse forums](https://discourse.llvm.org/), [Discord
chat](https://discord.gg/xS7Z362),
[LLVM Office Hours](https://llvm.org/docs/GettingInvolved.html#office-hours) or
[Regular sync-ups](https://llvm.org/docs/GettingInvolved.html#online-sync-ups).

The LLVM project has adopted a [code of conduct](https://llvm.org/docs/CodeOfConduct.html) for
participants to all modes of communication within the project.

## Сборка процедурно-параметрического расширения (Linux x86-64)

Укажите `-DLLVM_ENABLE_PROJECTS='clang;lld'`. Clang компилирует ППП, отдельный
проход оптимизации входит в LLVM (`opt`), а **LLD из этого репозитория**
формирует таблицы и числовые теги. Системные `ld` и `ld.lld` его не заменяют.
Для этой сборки не нужны `clang-tools-extra`, `compiler-rt` или другие runtimes;
Clang использует системную C-библиотеку. Для `clangd` можно отдельно добавить
`clang-tools-extra`.

Из корня репозитория в окружении с CMake, Ninja, C/C++-компиляторами и Python:

```sh
CMAKE_BUILD_PARALLEL_LEVEL=4 ./ppc-build.sh build
BUILD_DIR=build python3 clang/test/CodeGen/check_all.py
```

Скрипт собирает `clang`, `lld` (включая `ld.lld`), `opt` и тестовые утилиты,
не весь монорепозиторий. По умолчанию: Debug, assertions, X86, общие библиотеки
и два параллельных задания. После пути сборки можно передавать параметры CMake:
например, `./ppc-build.sh build -DLLVM_CCACHE_BUILD=ON` включает установленный
`ccache`. `./ppc-build.sh --configure-only build-nav` создаёт
`build-nav/compile_commands.json` без запуска компиляции.

Для линковки программы на текущем ABI:

```sh
build/bin/clang -O2 -fno-pic -fno-pie -no-pie \
  --ld-path="$PWD/build/bin/ld.lld" program.c -o program
```

Для x86-64 ELF LLD также поддерживает PIC/PIE-таблицы с динамическими
релокациями. Это не объединяет специализации и обработчики независимых DSO.

`check_all.py` запускает один `llvm-lit`: Clang-тесты ППП, LLVM-тесты прохода
`pp-dispatch` и проверку статических таблиц в LLD. CI дополнительно запускает
проверки Sema, валидации метаданных LLD, IFUNC и интерпозиции.

### Сборка и тесты в Docker

```sh
docker build -t llvm-builder .
CMAKE_BUILD_PARALLEL_LEVEL=4 ./run_docker.sh "$PWD/build-docker"
docker run --rm --user "$(id -u):$(id -g)" -e HOME=/tmp -e BUILD_DIR=/build \
  --mount "type=bind,src=$PWD,dst=/src,readonly" \
  --mount "type=bind,src=$PWD/build-docker,dst=/build" \
  --entrypoint python3 llvm-builder /src/clang/test/CodeGen/check_all.py
```

Не смешивайте один каталог сборки между Docker и нативным CMake: в
`compile_commands.json` и конфигурации `lit` сохраняются пути окружения сборки.
