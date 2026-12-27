#pragma once
#include <chrono>
#include <cstdint>

namespace XeMfgMotion
{
enum class Phase
{
    Waiting,
    Paused,
    Matched,
    Skipped,
    Failed,
    Active
};

// Published by a live NGX feature. No texture or provider pointers cross into the menu.
struct Status
{
    using Clock = std::chrono::steady_clock;
    Clock::time_point updated {};
    Phase phase = Phase::Waiting;
    uint32_t sourceWidth = 0, sourceHeight = 0, targetWidth = 0, targetHeight = 0;
    const char* reason = nullptr; // string literal

    // Same timeout as State::DlssgDetectedInterpolationCount when a game stops calling NGX.
    Status Current(Clock::time_point now) const
    {
        return now - updated < std::chrono::milliseconds(500) ? *this : Status {};
    }
};
} // namespace XeMfgMotion
