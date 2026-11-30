# Working on unuran-sampling

Library sources live in `unuran-sampling/`, tests in `tests/legacy_comparison/`, and benchmarks in `tests/benchmarks/`. The pinned PySATL/unuran snapshot lives in `3rd_party/unuran_legacy/pysatl-unuran/`. Preserve its original sources and license. The C reference target is reserved for tests and benchmarks.

Run `bazel test //...` from the repository root. Bazel's version is set in `.bazelversion`, and dependencies are defined in `MODULE.bazel` and `MODULE.bazel.lock`. After building, run `python3 tools/compile_commands.py` to regenerate the compilation database for clangd and clang-tidy.

[CONTRIBUTING.md](CONTRIBUTING.md) describes the branch, commit, and review rules. Checks run in [GitHub Actions](.github/workflows/). For commit or push requests, use the [commit-and-push skill](.agents/skills/commit-and-push/SKILL.md).
