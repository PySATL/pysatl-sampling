# Architecture

This document describes the stable architecture of `rvgen` and its integration
with `pysatl-core`. It is independent of any single milestone. Project context,
goals, and vocabulary are in [README.md](README.md); the first implementation is
described in [m1-pinv.md](m1-pinv.md).

## 1. Purpose

The architecture must support:

- multiple sampling methods behind one Python-facing API;
- continuous and, later, discrete distributions;
- a C++ API that is usable without Python;
- an immutable prepared generator that can be shared between threads;
- a uniform source supplied by the caller;
- setup errors as values, without process-global error state;
- differential verification against the C UNU.RAN implementation.

The architecture is shaped by one rule: **the method is the only place that
knows how to turn a distribution into samples**. The binding, the Core adapter,
and the distribution view do not contain method-specific sampling logic.

## 2. System context

```mermaid
flowchart LR
    subgraph Core["pysatl-core"]
        D["Distribution"]
        S["PysatlSamplingStrategy"]
        A["Core adapter"]
    end

    subgraph Sampling["pysatl-sampling"]
        B["internal nanobind binding"]
        F["rvgen factory"]
        G["Prepared generator"]
        V["ContinuousView / DiscreteView"]
    end

    subgraph Test["tests only"]
        L["UNU.RAN 1.12.0 C oracle"]
        H["replay differential harness"]
    end

    D --> S --> A --> B --> F
    F --> V
    F --> G
    G --> B
    B --> S
    H --> G
    H --> L
```

Responsibilities:

- `pysatl-core` resolves characteristics, knows the distribution, and owns the
  public sampling strategy.
- The Core adapter converts resolved characteristics into a native view.
- `pysatl-sampling` validates the view, selects or creates a method, prepares a
  generator, and fills an output buffer.
- The legacy C implementation is used only by tests. Product targets must not
  link it.

### 2.1 Migration map

`pysatl-sampling` replaces the UNU.RAN-backed native path inside `pysatl-core`.
It does not replace the distribution model or the `SamplingStrategy` interface.

| Area | Current | Target |
|---|---|---|
| Distribution model, characteristics, support, transformations | `pysatl-core` | Unchanged, still `pysatl-core` |
| `SamplingStrategy` interface | `pysatl-core` | Unchanged, still `pysatl-core` |
| Default PPF strategy | `pysatl-core` | Unchanged |
| UNU.RAN-backed strategy and sampler | `pysatl_core.sampling.unuran.**` | Replaced by a new Core strategy over `pysatl-sampling` |
| CFFI bindings and `subprojects/unuran-pysatl` | `pysatl-core` | Removed after parity |
| UNU.RAN C sources | Product dependency | Test oracle only |
| Method requirements and automatic method selection | `pysatl-core` helpers | `pysatl-sampling` |
| RNG | Process-global URNG and a Python callback per draw | Strategy-owned generator or seed, NumPy `BitGenerator`, native batch |
| Native sampling methods | UNU.RAN C | `rvgen` C++ methods; PINV first |

The old UNU.RAN path remains available until the new path covers the required
cases. Removing it is a later milestone, not part of M1.

## 3. Architectural invariants

These invariants apply to every method:

1. **No global mutable state.** No default URNG, no global error code, no global
   log stream, and no `exit()` from library code.
2. **Setup and sampling are separate.** Setup may be expensive and may fail.
   Sampling is cheap and has no recoverable errors.
3. **Prepared generators are immutable.** A generator owns its tables and does
   not own a uniform source.
4. **Uniform sources are passed per call.** Sampling borrows the source, so a
   prepared generator can be shared between threads with independent sources.
5. **Batch is the primary API.** The scalar path is a convenience wrapper over
   the batch path, not the other way around.
6. **Errors are values at setup.** Setup returns `Result<Generator>`. The
   Python boundary translates the error into an exception.
7. **The method owns its requirements.** The method declares what it needs from
   a distribution; the runtime does not maintain a separate, divergent table.

## 4. Components

| Component | Responsibility |
|---|---|
| `ContinuousView` | Non-owning, type-erased view of a continuous distribution |
| `DiscreteView` | Non-owning, type-erased view of a discrete distribution; later milestone |
| `UniformSource` | Concept for a source of uniforms in `(0, 1)` |
| `StdEngine` | Adapter over a C++ uniform random bit generator |
| `FnUrng` | Adapter over a C function pointer and state, used by bindings |
| `ReplayUrng` | Deterministic stream used by differential tests |
| `Params` | Per-method typed configuration |
| `Generator` | Per-method immutable prepared generator |
| `Result<T>` / `SetupError` | Setup error handling |
| `make_continuous` | Runtime factory for continuous methods |
| `make_discrete` | Runtime factory for discrete methods; later milestone |
| `ContinuousSampler` | Type-erased owning facade over a prepared generator |

The factory exists so that adding a method does not change the Python or
Core-facing API. A new method adds its own namespace, `Params`, `Generator`, and
one registry entry.

## 5. Distribution contract

A distribution view exposes a set of optional capabilities. The method declares
which capabilities it requires.

### 5.1 Continuous view

| Capability | Meaning |
|---|---|
| `pdf(x)` | Probability density at `x` |
| `cdf(x)` | Cumulative distribution at `x` |
| `dpdf(x)` | Derivative of the density; needed by rejection methods |
| `support` | Interval, possibly infinite |
| `center` | A point near the mode or mean, used by some methods |
| `mode` | A mode, when known |

The view is non-owning and must not outlive the callables it refers to. For a
table method, the callables are needed only during setup. For a method that
evaluates the density during sampling, the prepared generator must own the
callback context. That ownership model is an explicit extension point.

### 5.2 Discrete view

The discrete path is not part of M1. It will need:

- a probability vector or a PMF callback;
- a finite or lattice support;
- an output type distinct from `double`.

The exact `DiscreteView` contract is deferred until the first discrete method is
implemented. The C++ API must not assume that every generator produces
`double`.

## 6. RNG contract

The prepared generator is immutable and does not own a random source. The
uniform source is passed to every sampling call.

```cpp
template <class G>
concept UniformSource = requires(G& g) {
    { g.next_double() } -> std::same_as<double>;
};
```

`next_double()` must return a value in the open interval `(0, 1)`. Inversion
methods evaluate `F^{-1}(u)`, so `0` and `1` are invalid inputs.

Python semantics follow NumPy and SciPy:

```python
strategy = PysatlSamplingStrategy(method="pinv", seed=42)
first = strategy.sample(10_000, distr)
second = strategy.sample(10_000, distr)  # continues the stream

strategy2 = PysatlSamplingStrategy(method="pinv", seed=42)
third = strategy2.sample(10_000, distr)  # equals first
```

Rules:

- `seed` and `rng` are mutually exclusive.
- If neither is provided, the strategy creates `numpy.random.default_rng()`.
- The RNG lives in the strategy, not in the prepared generator.
- A successful or failed setup does not consume random numbers.
- Consecutive batches advance the stream and therefore differ.
- A new strategy with the same seed starts the same stream.
- `sample(..., rng=...)` may override the source for one call.
- Reproducibility is guaranteed within the same version, platform, compiler
  flags, method, and parameters. It is not promised across releases or
  platforms.
- A prepared generator may be shared between threads; a `BitGenerator` may not.
  Each thread uses its own source.

In C++, `StdEngine`, `FnUrng`, and `ReplayUrng` implement the concept.
`ReplayUrng` is the basis of differential testing.

## 7. Lifecycle, ownership, and threading

```text
ContinuousView  --setup-->  Result<Generator>
                                  |
                                  | owns tables
                                  v
                         immutable prepared generator
                                  |
                         sample(span, urng) const
                                  |
                                  v
                         caller-owned output buffer
```

- Setup consumes the view only for the duration of the call.
- Setup returns either an owning generator or a `SetupError`.
- The generator owns its tables and other prepared state.
- Sampling borrows the generator and the uniform source.
- Sampling writes into a caller-provided `std::span`.
- A generator is safe to share between threads if each thread supplies its own
  source and output buffer.

For table methods, no Python callback is needed during sampling. For methods
that evaluate the density during sampling, the generator must own its callback
context and the binding must keep the Python objects alive. That path is not
part of M1.

## 8. C++ API

The stable part of the API is the distribution view, the uniform source, the
result type, the method pattern, and the runtime factory.

```cpp
class ContinuousView {
public:
    using Fn = double (*)(const void* ctx, double x);

    template <class D>
    static ContinuousView of(const D& distribution) noexcept;

    double pdf(double x) const;
    double cdf(double x) const;       // valid only when has_cdf()
    bool has_cdf() const noexcept;
    Interval support() const noexcept;
    std::optional<double> center() const noexcept;
    Capabilities capabilities() const noexcept;
};
```

A method follows this pattern:

```cpp
namespace rvgen::example {

struct Params {
    // Typed method configuration.
};

class Generator {
public:
    static Result<Generator> setup(const ContinuousView& distribution,
                                   const Params& params = {});

    template <UniformSource G>
    void sample(std::span<double> out, G& urng) const;

    // Optional, for inversion methods.
    double quantile(double u) const;
};

}  // namespace rvgen::example
```

The runtime factory is the extension point:

```cpp
Result<ContinuousSampler> make_continuous(std::string_view method,
                                          const ContinuousView& distribution,
                                          ParamList params = {});
```

`ContinuousSampler` owns a type-erased prepared generator. It exposes batch
sampling and, for inversion methods, `quantile`. The virtual call happens once
per batch, not once per variate.

## 9. Python API and Core integration

The supported Python entry point is the Core strategy. The native extension
object behind it is an internal binding detail, currently called `Sampler`. It
is not a public API in M1.

The binding object:

- receives a `ContinuousView`, a method name, and typed method parameters;
- calls the native factory;
- owns the prepared sampler returned by setup;
- exposes batch sampling to the Core adapter.

The adapter to `pysatl-core` lives in `pysatl-core`, because only Core knows the
`Distribution` model and its characteristic graph. It implements the existing
strategy contract:

```python
class PysatlSamplingStrategy:
    def __init__(self, method="auto", seed=None, rng=None, **params): ...
    def sample(self, n, distr, **options): ...
```

The adapter:

1. resolves `pdf`, `cdf`, `support`, and optional `center` through
   `distr.query_method`;
2. builds the native view;
3. creates or reuses a prepared sampler;
4. calls the native batch sample with the strategy's RNG;
5. returns a `float64` array of shape `(n,)`.

Why there is no public Python `Sampler` in M1:

- one supported Python API is easier to document, version, and support;
- a public `Sampler` would duplicate distribution resolution and support
  handling that Core already owns;
- the C++ API already covers direct native use without Python;
- a direct Python API can be added later without changing the strategy
  contract.

`pysatl-sampling` does not import `pysatl-core`.

## 10. Caching and invalidation

Prepared samplers are cached by distribution identity plus setup configuration:

```text
(id(distribution), method, params, characteristic version)
```

The RNG is not part of the cache key. A cache entry is created only after a
successful setup. If setup fails, no entry is stored and a later call may retry.

If a distribution can change its characteristics after the first sample, the
cache key must include a version or the entry must be invalidated. The exact
versioning mechanism belongs to the Core adapter, because `pysatl-core` owns
the mutable state.

## 11. Error model

| Situation | Behaviour |
|---|---|
| Invalid method parameters | `SetupError` → `ValueError` in Python |
| Missing required capability | `SetupError` → `ValueError` |
| Invalid or zero density | `SetupError` → `ValueError` |
| Unknown method name | `SetupError` → `ValueError` |
| Exception in a Python callback | Propagates to the Python caller |
| Sampling after successful setup | No recoverable error |
| Negative sample size | `ValueError` |
| Zero sample size | Empty output array |

Library code never calls `exit()` and never relies on a global `errno`.

## 12. Verification strategy

Verification has three levels.

### 12.1 Replay differential

The same sequence of uniforms is fed to C UNU.RAN and to `rvgen`. Inversion
methods are deterministic for a given stream. The test compares returned
values, the number of consumed uniforms, and setup success or failure for the
same inputs. The C oracle is built with `-ffp-contract=off` so that FMA
contraction does not create artificial differences. Tolerances are defined per
milestone.

### 12.2 Method properties

Each method defines its own mathematical invariants:

- inversion: `max_u |F(F^{-1}(u)) - u| <= u_resolution`;
- rejection: `squeeze <= pdf <= hat` on a grid;
- discrete: probabilities sum to one and the support is respected.

### 12.3 Statistical tests

Statistical tests use a fixed seed and a large sample. They are a secondary
signal: the primary correctness signal is the replay differential. A
statistical gate must account for multiple comparisons to avoid flaky CI.

## 13. Build and platform policy

| Item | Initial policy |
|---|---|
| Build system | Bazel via Bazelisk, bzlmod |
| Binding | nanobind |
| OS | Linux x86_64 on M1 |
| Compiler | GCC 13+ on M1 |
| Language | C++23 |
| Python | CPython 3.12+ |

Clang, macOS, Windows/MSVC, and published wheels are later milestones.

CI builds and tests the native library and the binding. Benchmarks are
collected as artifacts and do not block a pull request until a stable baseline
and a stable CI environment exist. The legacy C oracle is test-only and must
not be linked into product targets.

## 14. Provenance and license

The behavioural reference is **UNU.RAN 1.12.0**. The project keeps the existing
`pysatl-sampling` repository and package name. The C++ core uses the working
name `rvgen`.

The intended project license is BSD-3-Clause. The repository currently declares
MIT in its `LICENSE` file, so the license file or the mixed-license layout must
be confirmed by the maintainer before release.

Only UNU.RAN files covered by the BSD permission may be used. The copyright
notice and license text must be preserved, and a `NOTICE` file will be added to
record the origin of derived code. Permission for versions 1.10–1.12 and for a
C++ translation must be confirmed with the UNU.RAN authors before a release
that contains derived code.

This document does not grant permission to copy code. Provenance is checked
during review of the code that is actually ported.

## 15. Extension points

The following items are outside the first milestone but must not require an API
break:

- `DiscreteView`, DGT, and DAU;
- NINV for distributions with only a CDF;
- HINV;
- TDR and AROU, which require `dpdf` and callback ownership during sampling;
- additional platforms and compilers;
- wheels and package publishing;
- removal of the legacy CFFI path after parity is proven;
- performance work and SIMD batch paths.
