#pragma once
#include <array>
#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace DbStudioAudio {
// Single-threaded, bounded stereo FIFO for the playback side. The caller
// serializes access and supplies packets in playback order. No allocation.
// A full buffer rejects the entire write; underruns produce silence.
template <std::size_t Capacity>
class StereoPlaybackBuffer {
    static_assert(Capacity > 0, "Capacity must be positive");
public:
    bool push(const float* left, const float* right, std::size_t frames) noexcept {
        if (!left || !right || frames == 0 || frames > Capacity - size_) return false;
        for (std::size_t i = 0; i < frames; ++i) {
            const auto pos = (read_ + size_ + i) % Capacity;
            left_[pos] = left[i];
            right_[pos] = right[i];
        }
        size_ += frames;
        return true;
    }
    std::size_t pop(float* left, float* right, std::size_t frames) noexcept {
        if (!left || !right) return 0;
        const auto available = std::min(frames, size_);
        for (std::size_t i = 0; i < available; ++i) {
            const auto pos = (read_ + i) % Capacity;
            left[i] = left_[pos];
            right[i] = right_[pos];
        }
        std::fill_n(left + available, frames - available, 0.0f);
        std::fill_n(right + available, frames - available, 0.0f);
        read_ = (read_ + available) % Capacity;
        size_ -= available;
        return available;
    }
    std::size_t size() const noexcept { return size_; }
    void reset() noexcept { read_ = 0; size_ = 0; }
private:
    std::array<float, Capacity> left_{}, right_{};
    std::size_t read_ = 0, size_ = 0;
};
} // namespace DbStudioAudio
