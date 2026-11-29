#pragma once
#include <cmath>
#include <cstdint>
#include <vector>

namespace gen {

// Small seedable RNG (xorshift64*). Deterministic for tests; seed from the game or the clock in the mod.
class Rng {
public:
    explicit Rng(std::uint64_t seed = 0x9E3779B97F4A7C15ULL) : s_(seed ? seed : 0x9E3779B97F4A7C15ULL) {}

    std::uint64_t next() {
        std::uint64_t x = s_;
        x ^= x >> 12; x ^= x << 25; x ^= x >> 27;
        s_ = x;
        return x * 0x2545F4914F6CDD1DULL;
    }
    // [0, 1)
    double unit() { return static_cast<double>(next() >> 11) * (1.0 / 9007199254740992.0); }
    bool chance(double p) { return p > 0.0 && (p >= 1.0 || unit() < p); }
    bool coin() { return (next() >> 63) != 0; }
    // [0, n)
    int below(int n) { return n <= 0 ? 0 : static_cast<int>(next() % static_cast<std::uint64_t>(n)); }
    // Standard normal (Box-Muller).
    double normal(double mean, double sd) {
        double u1 = unit(); if (u1 < 1e-300) u1 = 1e-300;
        double u2 = unit();
        return mean + sd * std::sqrt(-2.0 * std::log(u1)) * std::cos(6.283185307179586 * u2);
    }
    // Weighted index; returns -1 if all weights <= 0.
    int weighted(const std::vector<double>& w) {
        double total = 0.0;
        for (double x : w) if (x > 0.0) total += x;
        if (total <= 0.0) return -1;
        double r = unit() * total;
        for (size_t i = 0; i < w.size(); ++i) {
            if (w[i] <= 0.0) continue;
            if (r < w[i]) return static_cast<int>(i);
            r -= w[i];
        }
        for (size_t i = w.size(); i-- > 0;) if (w[i] > 0.0) return static_cast<int>(i);
        return -1;
    }

private:
    std::uint64_t s_;
};

} // namespace gen
