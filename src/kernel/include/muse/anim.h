// Muse animation model — motion over time is data on the clock edge.
//
// An Anim is an ordered list of keyframes; sample(anim, ms) is the single
// pure function mapping clock-ms to a value. Sampling is a function of
// progress, not a per-frame physics step, so replay is deterministic on every
// target. No wall clock, no accumulated velocity.
#ifndef MUSE_ANIM_H
#define MUSE_ANIM_H

#include "ir.h"

#include <cmath>
#include <vector>

namespace muse {

struct Key {
    int     t = 0;      // ms; strictly increasing across the keyframe list
    double  v = 0;      // value (position, opacity, scale…)
    Ease    ease = Ease::InOut;
};

struct Anim {
    std::vector<Key> keys;
    int duration() const { return keys.empty() ? 0 : keys.back().t; }
};

// Pure easing functions of normalized progress p in [0,1].
inline double ease_apply(Ease e, double p) {
    switch (e) {
        case Ease::Linear: return p;
        case Ease::In:     return p * p;
        case Ease::Out:    return 1.0 - (1.0 - p) * (1.0 - p);
        case Ease::InOut:
            return (p < 0.5) ? 2.0 * p * p
                             : 1.0 - (-2.0 * p + 2.0) * (-2.0 * p + 2.0) / 2.0;
        case Ease::Spring: {
            // Damped harmonic closed form sampled over progress (motionone port).
            const double mass = 1.0, stiffness = 170.0, damping = 26.0;
            double w0 = std::sqrt(stiffness / mass);
            double zeta = damping / (2.0 * std::sqrt(stiffness * mass));
            if (p <= 0.0) return 0.0;
            if (p >= 1.0) return 1.0;
            if (zeta < 1.0) {
                double wd = w0 * std::sqrt(1.0 - zeta * zeta);
                return 1.0 - std::exp(-zeta * w0 * p) *
                       ((zeta * w0 / wd) * std::sin(wd * p) + std::cos(wd * p));
            }
            double r0 = -w0 * (zeta - std::sqrt(zeta * zeta - 1.0));
            double r1 = -w0 * (zeta + std::sqrt(zeta * zeta - 1.0));
            double a = -1.0 / (r0 - r1);
            return 1.0 - (a * std::exp(r0 * p) + (1.0 - a) * std::exp(r1 * p));
        }
    }
    return p; // unreachable — exhaustive
}

// The value the animated property holds at `ms`. Holds the ends, otherwise
// eased lerp by the lower keyframe's easing. A spring may overshoot — correct,
// never clamped.
inline double sample(const Anim& a, int ms) {
    if (a.keys.empty()) return 0.0;
    if (ms <= a.keys.front().t) return a.keys.front().v;
    if (ms >= a.keys.back().t)  return a.keys.back().v;
    size_t i = 0;
    while (i + 1 < a.keys.size() && a.keys[i + 1].t <= ms) ++i;
    const Key& lo = a.keys[i];
    const Key& hi = a.keys[i + 1];
    double span = static_cast<double>(hi.t - lo.t);
    double p = span == 0.0 ? 0.0 : (ms - lo.t) / span;
    double e = ease_apply(lo.ease, p);
    return lo.v + (hi.v - lo.v) * e;
}

} // namespace muse
#endif // MUSE_ANIM_H
