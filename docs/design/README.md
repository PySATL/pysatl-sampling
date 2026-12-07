# PySATL Sampling design

This directory contains the design documents for PySATL Sampling. The documents
record decisions and their consequences. A document is authoritative once it is
merged to `main`.

## What this repository is

`pysatl-sampling` is the native sampling backend for PySATL. It provides random
variate generation methods, a C++ API, and Python bindings. The C++ core uses
the working name `rvgen`.

The package is consumed by `pysatl-core` through a sampling strategy. It can
also be used as a C++ library without `pysatl-core`. A direct public Python API
is not part of M1.

## Why it exists

`pysatl-core` owns the distribution model, characteristic resolution, support,
and the sampling strategy interface. Its current native path builds UNU.RAN C
sources through CFFI and uses process-global random state. That path has known
defects around parameter ownership, shifted distributions, cached samplers,
seed support, and per-variate Python callbacks.

`pysatl-sampling` moves the native method implementation and the Python binding
into a separate library with explicit ownership, an immutable prepared
generator, batch sampling, and a reproducible RNG contract. UNU.RAN remains a
test oracle; it is not linked into product targets.

## Scope and boundaries

| Area | Owner |
|---|---|
| Distribution model, characteristics, support, characteristic resolution | `pysatl-core` |
| Sampling strategy interface used by `Distribution.sample()` | `pysatl-core` |
| Adapter from resolved characteristics to the native sampler | `pysatl-core` integration layer |
| Method requirements, setup, validation, prepared generators, batch sampling | `pysatl-sampling` |
| C++ API and Python binding | `pysatl-sampling` |
| RNG contract on the native side | `pysatl-sampling` |
| Reference implementation for tests | UNU.RAN 1.12.0, test-only |

`pysatl-sampling` does not import `pysatl-core`. The dependency points from Core
to the native package.

## Design principles

1. **Correctness before speed.** A fast sampler that samples from the wrong
   distribution is not useful.
2. **Oracle-based verification.** Native results are compared with UNU.RAN on
   the same uniform stream, not only with statistical tests.
3. **No global mutable state.** No default URNG, no global error variable, no
   global stream, and no `exit()` from library code.
4. **Explicit ownership.** Setup returns an owning generator. Sampling borrows
   the generator and the uniform source.
5. **Batch first.** The Python hot path is one native call per batch, not one
   call per variate.
6. **Python-first product, C++ first-class API.** The Python package is the main
   consumer, but the C++ API is designed, documented, and tested as a public
   interface.
7. **Reproducible builds and provenance.** Dependencies are pinned, and
   UNU.RAN-derived code carries explicit attribution.
8. **Small scope.** A milestone proves one path end to end. Extension points are
   added only where they prevent an API break later.

## Vocabulary

- **`pysatl-core`** — the Python library that owns distributions and resolves
  their characteristics.
- **`rvgen`** — the working name of the C++ sampling core in this repository.
- **Method** — an algorithm that turns a distribution description into a
  prepared generator, for example PINV or DGT.
- **Setup** — the expensive phase that validates inputs and builds method
  tables.
- **Prepared generator** — the immutable result of setup. It samples from a
  uniform source and does not own one.
- **`ContinuousView`** — the non-owning, type-erased view of a continuous
  distribution passed to a method.
- **`UniformSource`** — the concept for a source of uniforms in the open
  interval `(0, 1)`.
- **Core adapter** — the code in `pysatl-core` that resolves characteristics and
  calls the native sampler. It is not part of `pysatl-sampling`.
- **M1** — the first milestone: one PINV vertical slice.
- **Legacy path** — the existing UNU.RAN C + CFFI integration in `pysatl-core`.

## Design documents

- [architecture.md](architecture.md) — stable architecture, contracts, and
  extension points.
- [m1-pinv.md](m1-pinv.md) — scope, verification, and acceptance criteria for
  the first milestone.

Architecture decision records may be added under `adr/` when a decision has
alternatives worth preserving. Until then, decisions live in the documents
above.

## Milestones

| Milestone | Meaning |
|---|---|
| **M1** | PINV end to end: Python strategy → nanobind → `rvgen` → `ndarray` |
| After M1 | DGT and NINV for parity with the current automatic method selection |
| Later | DAU, HINV, additional platforms, wheels, removal of the legacy CFFI path |
| Out of scope for now | TDR, AROU, multivariate methods, string API, built-in distribution catalogue |

Milestones describe capability boundaries, not dates.

## Changing these documents

Design changes are proposed as pull requests to this directory. Keep documents
focused on decisions and trade-offs. Move implementation details to code
comments or to a separate document when they become stable.
