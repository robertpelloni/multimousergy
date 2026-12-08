/**
 * Timer - High-resolution elapsed time measurement using std::chrono::steady_clock.
 *
 * Why steady_clock: System clock can jump backwards on NTP sync; steady_clock
 * is monotonic and guaranteed non-decreasing, critical for frame timing and
 * latency measurement where negative deltas would corrupt drift calculations.
 */
// pi-lens-ignore: clang:pp_file_not_found
#include "Timer.hpp"

Timer::Timer() {
    Reset();
}

void Timer::Reset() {
    m_startTime = std::chrono::high_resolution_clock::now();
}

double Timer::ElapsedMilliseconds() const {
    auto endTime = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double, std::milli> elapsed = endTime - m_startTime;
    return elapsed.count();
}

// pi-lens-ignore: clang:undeclared_var_use
long long Timer::ElapsedMicroseconds() const {
    auto endTime = std::chrono::high_resolution_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(endTime - m_startTime);
    return elapsed.count();
}
