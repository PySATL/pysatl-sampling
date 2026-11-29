# UNU.RAN 1.12.0 test oracle

The `upstream/` directory contains the source tree needed to build the oracle and
its licensing and attribution files. It was extracted from the
[official UNU.RAN 1.12.0 release](https://statmath.wu.ac.at/unuran/unuran-1.12.0.tar.gz).
The release archive's SHA-256 is
`aba0846715a486ded86cb208b091ea92a043f27281241e96a01a126de1ca0a85`.

Bazel builds these files directly through `//3rd_party/unuran_legacy`. The Bazel
manifest and platform configuration live alongside the upstream files. Preserve
upstream source formatting and the notices in [COPYING](upstream/COPYING) and
[AUTHORS](upstream/AUTHORS).
