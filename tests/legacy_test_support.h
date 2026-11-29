#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <span>
#include <stdexcept>

#include "unuran.h"

namespace test::legacy {
class Stream {
  public:
    explicit Stream(std::span<const double> uniforms) : uniforms_(uniforms) {
        if (uniforms_.empty())
            throw std::invalid_argument("Replay stream requires at least one value");
    }

    double next() { return uniforms_[draws_++ % uniforms_.size()]; }
    std::size_t draws() const { return draws_; }
    static double callback(void *state) { return static_cast<Stream *>(state)->next(); }

  private:
    std::span<const double> uniforms_;
    std::size_t draws_ = 0;
};

class Oracle {
  public:
    explicit Oracle(Stream &stream)
        : rng_(unur_urng_new(Stream::callback, &stream), unur_urng_free) {
        const std::array weights{1.0, 0.0, 3.0};
        std::unique_ptr<UNUR_DISTR, decltype(&unur_distr_free)> dist(unur_distr_discr_new(),
                                                                     unur_distr_free);
        if (!rng_ || !dist ||
            unur_distr_discr_set_pv(dist.get(), weights.data(), weights.size()) != UNUR_SUCCESS)
            throw std::runtime_error("DGT distribution setup failed");
        initialize_default_rng();
        std::unique_ptr<UNUR_PAR, decltype(&unur_par_free)> par(unur_dgt_new(dist.get()),
                                                                unur_par_free);
        if (!par || unur_set_urng(par.get(), rng_.get()) != UNUR_SUCCESS)
            throw std::runtime_error("DGT RNG setup failed");
        gen_.reset(unur_init(par.release()));
        if (!gen_)
            throw std::runtime_error("DGT initialization failed");
    }

    int next() { return unur_sample_discr(gen_.get()); }

  private:
    static void initialize_default_rng() {
        // The fork requires a default before unur_dgt_new(), even with an explicit replay RNG.
        static const auto default_rng = [] {
            std::unique_ptr<UNUR_URNG, decltype(&unur_urng_free)> rng(
                unur_urng_new([](void *) { return 0.5; }, nullptr), unur_urng_free);
            if (!rng)
                throw std::runtime_error("UNU.RAN default RNG allocation failed");
            unur_set_default_urng(rng.get());
            unur_set_default_urng_aux(rng.get());
            return rng;
        }();
    }

    std::unique_ptr<UNUR_URNG, decltype(&unur_urng_free)> rng_;
    std::unique_ptr<UNUR_GEN, decltype(&unur_free)> gen_{nullptr, unur_free};
};
} // namespace test::legacy
