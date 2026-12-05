# Working on unuran-sampling

Library sources live in `unuran-sampling/`, tests in `tests/legacy_comparison/`, and benchmarks in `tests/benchmarks/`. The PySATL/unuran submodule at `3rd_party/unuran_legacy/pysatl-unuran/` provides the C reference for tests and benchmarks. Make changes to its sources in PySATL/unuran and update the pinned submodule commit in this repository.

From the repository root, run `git submodule update --init` before `bazel test //...`. Bazel's version is set in `.bazelversion`, and dependencies are defined in `MODULE.bazel` and `MODULE.bazel.lock`. After building, run `python3 tools/compile_commands.py` to regenerate the compilation database for clangd and clang-tidy.

[CONTRIBUTING.md](CONTRIBUTING.md) describes the branch, commit, and review rules. Checks run in [GitHub Actions](.github/workflows/).
