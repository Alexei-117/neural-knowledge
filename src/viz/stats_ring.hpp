#pragma once

#include <array>
#include <cstddef>

namespace nk::viz {

template <std::size_t N>
class StatsRing {
public:
    void push(float v) noexcept {
        data_[head_] = v;
        head_ = (head_ + 1) % N;
        if (size_ < N) ++size_;
    }

    // Write the values in chronological order into `out` (which must have
    // capacity >= N). Returns the number written (== size()).
    std::size_t copyOrdered(float* out) const noexcept {
        const std::size_t start = (head_ + N - size_) % N;
        for (std::size_t i = 0; i < size_; ++i) {
            out[i] = data_[(start + i) % N];
        }
        return size_;
    }

    std::size_t size() const noexcept { return size_; }
    static constexpr std::size_t capacity() noexcept { return N; }

private:
    std::array<float, N> data_{};
    std::size_t          head_ = 0;
    std::size_t          size_ = 0;
};

}  // namespace nk::viz
