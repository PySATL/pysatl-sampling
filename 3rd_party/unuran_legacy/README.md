# PySATL/unuran test oracle

The `pysatl-unuran/` submodule points to [PySATL/unuran](https://github.com/PySATL/unuran).
Initialize the pinned revision from the repository root with
`git submodule update --init`.

Bazel builds the C sources under `pysatl-unuran/unuran/src/` through
`//3rd_party/unuran_legacy`. The target is restricted to tests. Its
`config.h` defines the options used by the pinned source tree.

After a change lands on PySATL/unuran's `main`, update the pinned revision from
the repository root:

```sh
git submodule update --remote --checkout -- 3rd_party/unuran_legacy/pysatl-unuran
bazel test //...
git add -- 3rd_party/unuran_legacy/pysatl-unuran
```

Commit the staged revision in this repository. Check the Bazel target and
`config.h` if the upstream source layout or build options change.

The submodule includes its [license](pysatl-unuran/license.txt) and
[attribution](pysatl-unuran/UNURAN_AUTHORS).
