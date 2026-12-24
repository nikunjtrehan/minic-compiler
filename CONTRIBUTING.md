# Contributing to MiniC

For a bug report, include the smallest `.mc` file that reproduces the problem,
the command, your operating system, compiler version, expected result and
actual output. Include stderr and the exit status for errors. Remove any
private data before posting.

## Making a change

1. Start a branch from `main`. Keep one behavior change per pull request.
2. For a language change, write the rule in [the grammar](docs/grammar.md)
   first. For a bug, add a test that fails on the old code.
3. Add focused cases under `tests/`. For execution changes, check stdout,
   stderr, exit status and the value returned by `main` at both optimization
   levels. Derive expectations independently. Two modes can share a bug.
4. Format touched C++ lines using the root `.clang-format` (tested with
   clang-format 19). Avoid unrelated changes to existing files.
5. Describe the failure, why the fix works, commands run and any skipped checks.

## Checking a branch

From a clean checkout on Linux, run `make -j2 integration`. The Makefile
does not track compiler flag changes. Use a fresh build directory when
changing flags. To exercise stack limits on Linux with GCC, run
`python3 tests/stack_profile.py`. See [coverage](docs/coverage.md) for
the instrumented build.

With CMake and Python 3.8 or newer on Linux or Windows, run the following
commands from the repository root. Repeat with `Debug` in place of
`Release` and a separate build directory.

```sh
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build-release --config Release --parallel 2
ctest --test-dir build-release -C Release --output-on-failure --no-tests=error
```

CI also runs a warning-as-error build, a compiler-only configuration and
Clang address and undefined behavior sanitizers. Keep generated executables,
coverage data and build directories out of commits.

## Publishing a release

Maintainers add a dated version section to the changelog and push a commit
with the single-line message `Release vX.Y.Z` to this repository's `main`.
Only after all checks pass does the release job tag that exact commit and
publish both tested archives with SHA-256 checksums. Use a new version for
subsequent releases. Never move an existing release tag.
