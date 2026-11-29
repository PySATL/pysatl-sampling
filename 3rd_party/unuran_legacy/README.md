# PySATL/unuran test oracle

The `pysatl-unuran/` directory is a local snapshot of
[PySATL/unuran at `d58250b`](https://github.com/PySATL/unuran/tree/d58250b54f249bc10e3cdf717026145647d63b7d).
The checked-in C sources identify themselves as UNU.RAN 1.9.0 in
`unuran/configure.ac`.

Bazel builds the C sources under `pysatl-unuran/unuran/src/` through
`//3rd_party/unuran_legacy`. The target is restricted to tests. Its
`config.h` defines the options used by the pinned source tree.

Keep the snapshot together with its [license](pysatl-unuran/license.txt) and
[attribution](pysatl-unuran/UNURAN_AUTHORS).
