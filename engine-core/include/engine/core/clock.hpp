#pragma once

// ============================================================================
// Deterministic fixed-timestep clock with spiral-of-death clamping
// and render interpolation alpha
// ============================================================================

#include <cstdint>
#include <chrono>

namespace engine::core {

class Clock {
public:
    using Duration = std::chrono::duration<double>;
    using TimePoint = std::chrono::steady_clock::time_point;

    explicit Clock(double fixed_dt = 1.0 / 60.0, double max_frame_time = 0.25)
        : fixed_dt_(fixed_dt)
        , max_frame_time_(max_frame_time)
        , accumulator_(0.0)
        , alpha_(0.0)
        , last_(std::chrono::steady_clock::now())
    {}

    // Call once per displayed frame
    void tick() {
        auto now = std::chrono::steady_clock::now();
        double frame_time = std::chrono::duration<double>(now - last_).count();
        last_ = now;

        // Spiral-of-death clamp
        if (frame_time > max_frame_time_) {
            frame_time = max_frame_time_;
        }

        accumulator_ += frame_time;
    }

    // Consume one simulation step if enough time has accumulated
    [[nodiscard]] bool should_simulate() const noexcept {
        return accumulator_ >= fixed_dt_;
    }

    void consume_simulation_step() noexcept {
        accumulator_ -= fixed_dt_;
        if (accumulator_ < 0.0) accumulator_ = 0.0;
    }

    // Interpolation factor for rendering (0..1)
    [[nodiscard]] double alpha() const noexcept {
        return accumulator_ / fixed_dt_;
    }

    [[nodiscard]] double fixed_dt() const noexcept { return fixed_dt_; }
    [[nodiscard]] double accumulator() const noexcept { return accumulator_; }

    // Wall-clock helpers
    [[nodiscard]] static double seconds_since_epoch() {
        using namespace std::chrono;
        return duration<double>(steady_clock::now().time_since_epoch()).count();
    }

private:
    double    fixed_dt_;
    double    max_frame_time_;
    double    accumulator_;
    double    alpha_;
    TimePoint last_;
};

} // namespace engine::core
