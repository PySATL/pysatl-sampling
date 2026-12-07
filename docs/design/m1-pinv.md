# M1: PINV vertical slice

This document defines the first milestone of `pysatl-sampling`. The stable
architecture and general contracts are in [architecture.md](architecture.md);
project context and vocabulary are in [README.md](README.md).

M1 proves one complete path:

```text
Distribution.sample()
  -> PysatlSamplingStrategy in pysatl-core
  -> internal nanobind binding
  -> rvgen::pinv::Generator::setup
  -> batch sample with a NumPy BitGenerator
  -> numpy.ndarray
```

It is intentionally narrow. The goal is to validate the architecture, the
binding, the integration with `pysatl-core`, and the verification methodology
on one method.

## 1. Scope

M1 delivers **PINV only**.

| Layer | Deliverable |
|---|---|
| `pysatl-sampling` C++ core | `rvgen::pinv::Params`, `rvgen::pinv::Generator`, batch sampling |
| `pysatl-sampling` binding | Internal nanobind binding object over the native PINV method |
| `pysatl-core` adapter | `PysatlSamplingStrategy` for the M1 path |
| Verification | Replay differential against C UNU.RAN 1.12.0 and a u-error check |
| Build | Bazel on Linux x86_64 with GCC 13+ |
| CI | Build, unit tests, and the differential test |

The existing CFFI path remains available. M1 adds a parallel native path; it
does not remove or replace the old path globally.

## 2. Non-goals

- DGT, NINV, DAU, HINV, TDR, and AROU.
- Discrete distributions.
- Multivariate distributions.
- The UNU.RAN string API and the function parser.
- A catalogue of built-in distributions.
- Removal of the legacy CFFI path.
- Windows, macOS, and non-GCC toolchains.
- Published wheels.
- A blocking performance regression gate in CI.

## 3. Data flow

```mermaid
flowchart LR
    D["Distribution.sample(n)"] --> S["PysatlSamplingStrategy"]
    S --> A["Core adapter: resolve pdf/cdf/support"]
    A --> B["internal nanobind binding"]
    B --> F["rvgen::make_continuous"]
    F --> G["pinv::Generator::setup"]
    G --> P["Prepared PINV tables"]
    R["NumPy BitGenerator"] --> B
    B --> H["batch sample(span, FnUrng)"]
    P --> H
    H --> O["numpy.ndarray float64 (n,)"]
```

1. The strategy resolves the distribution characteristics.
2. The Core adapter builds a `ContinuousView`.
3. The internal binding calls `make_continuous("pinv", view, params)`.
4. `pinv::Generator::setup()` evaluates the PDF and optional CDF and builds its
   tables.
5. The Core adapter caches the prepared sampler after a successful setup.
6. The strategy calls the native batch sample with its RNG. The binding locks
   the NumPy `BitGenerator`, releases the GIL, and calls
   `sample(span<double>, FnUrng)`.
7. The filled buffer becomes an owning `numpy.ndarray` of shape `(n,)` and dtype
   `float64`.

## 4. PINV contract

### 4.1 Inputs

| Input | Required | Notes |
|---|---|---|
| `pdf(x)` | yes | Must return a finite non-negative value in the support |
| `cdf(x)` | no | May improve setup; PINV can integrate the PDF |
| `support` | no | May be infinite; PINV estimates tail cut-offs |
| `center` | no | Must not default to zero for shifted distributions |
| `mode` | no | Optional hint |

The Core adapter should pass a center when `pysatl-core` can provide one. The
old integration failed for `Normal(100, 1)` because the center was effectively
zero.

### 4.2 Parameters

```cpp
namespace rvgen::pinv {

struct Params {
    int order = 5;
    double u_resolution = 1e-10;
};

}
```

- `order` is the polynomial order used by the interpolation.
- `u_resolution` is the maximal tolerated u-error.

Both values must be passed from Python explicitly or use the documented
defaults. Unknown parameters are errors, not silently ignored.

### 4.3 Generator

```cpp
namespace rvgen::pinv {

class Generator {
public:
    static Result<Generator> setup(const ContinuousView& distribution,
                                   const Params& params = {});

    template <UniformSource G>
    void sample(std::span<double> out, G& urng) const;

    double quantile(double u) const;
};

}
```

`setup` returns `SetupError` for invalid input. After a successful setup the
generator is immutable and does not call Python callbacks.

`quantile` is part of the PINV API because PINV is an inversion method. The M1
integration only requires `sample`; `quantile` may be tested separately.

## 5. RNG behaviour in M1

The general contract is in [architecture.md](architecture.md#6-rng-contract).
M1 must satisfy the following:

```python
strategy = PysatlSamplingStrategy(method="pinv", seed=42)
first = strategy.sample(10_000, distr)
second = strategy.sample(10_000, distr)  # continues the stream

strategy2 = PysatlSamplingStrategy(method="pinv", seed=42)
third = strategy2.sample(10_000, distr)  # equals first
```

- The RNG lives in the strategy.
- Setup does not consume random numbers.
- `sample(0)` returns an empty array.
- `sample(-1)` raises `ValueError`.
- A per-call `rng=` override is allowed.

## 6. Caching in M1

Prepared PINV samplers are cached by distribution identity plus setup
configuration. The RNG is not part of the key. A cache entry is created only
after a successful setup.

For M1, distributions are assumed to be immutable after the first sample. If
`pysatl-core` supports mutated characteristics, the adapter must add a version
or invalidate the entry.

## 7. Verification

### 7.1 Replay differential

The same sequence of uniforms is fed to C UNU.RAN 1.12.0 and to `rvgen`. PINV
is deterministic for a given uniform stream. The test compares:

- the returned values;
- the number of consumed uniforms;
- setup success or failure for the same inputs.

Initial tolerance: `1e-12` absolute or relative, whichever is larger. The
tolerance will be calibrated after the first implementation. The C oracle is
built with `-ffp-contract=off` so that FMA contraction does not create
artificial differences.

### 7.2 Method properties

- `max_u |F(F^{-1}(u)) - u| <= u_resolution`;
- default `u_resolution = 1e-10`;
- values stay inside the support;
- setup fails cleanly for a zero or invalid density.

Test distributions:

- `Normal(0, 1)`;
- `Normal(100, 1)` as a regression for the shifted-distribution defect;
- a truncated distribution;
- a distribution with a heavy tail;
- a distribution with an almost vanishing PDF at the boundary.

### 7.3 Statistical tests

Statistical tests are not a blocking CI gate in M1. They will be added later
with a fixed seed, a large sample, and a threshold that accounts for multiple
comparisons. The primary correctness signal remains the replay differential.

## 8. Build and CI

M1 targets:

| Item | Value |
|---|---|
| OS | Linux x86_64 |
| Compiler | GCC 13+ |
| Language | C++23 |
| Build system | Bazel via Bazelisk, bzlmod |
| Binding | nanobind |
| Python | CPython 3.12+ |

CI runs:

- `bazel build //...`;
- `bazel test //...`;
- the replay differential test;
- the PINV unit tests.

Benchmarks are collected as artifacts. They do not block a pull request until a
stable baseline and a stable CI environment exist.

## 9. Acceptance criteria

- [ ] `rvgen` builds on Linux x86_64 with GCC 13+ through Bazel.
- [ ] The nanobind module imports successfully.
- [ ] The internal binding can create a PINV sampler and fill an output buffer.
- [ ] `Distribution.sample()` through `PysatlSamplingStrategy` returns
      `float64` with shape `(n,)`.
- [ ] The replay differential test against C UNU.RAN 1.12.0 passes.
- [ ] PINV satisfies `u_error <= 1e-10` on the agreed test distributions.
- [ ] `Normal(100, 1)` works without a center-related setup failure.
- [ ] Seed semantics match section 5.
- [ ] `sample(0)` returns an empty array and `sample(-1)` raises `ValueError`.
- [ ] The M1 path does not use CFFI; the existing CFFI path remains available.
- [ ] CI builds and runs the M1 tests on Linux/GCC.

## 10. Risks

| Risk | Mitigation |
|---|---|
| PINV numerical edge cases are harder than expected | Start with the replay differential and the listed edge cases; expand the test set as failures appear |
| A license or provenance issue appears during porting | Confirm provenance and permission before copying code; keep attribution from the first commit |
| GIL/lock handling in the binding is incorrect | Test exceptions, zero-size batches, and repeated calls; keep the lock scope small |
| The Core adapter caches a stale sampler | Key the cache by distribution identity and setup configuration; test reuse across distributions |
| CI has no performance baseline | Treat benchmarks as artifacts, not gates, until a stable baseline exists |
