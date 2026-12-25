#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace paq6next {

// Per-regime, per-bit online expert reliability gate. Each specialist's
// probability is pulled toward neutral until its recent predictions prove useful.
// The update uses deterministic integer arithmetic shared by encoder and decoder.
template <std::size_t PredictorCount, std::size_t RegimeCount>
class AdaptivePredictorRouter final {
public:
    using Predictions = std::array<std::uint16_t, PredictorCount>;

    AdaptivePredictorRouter() noexcept {
        for (auto& regime : reliability_)
            for (auto& bit : regime)
                bit.fill(32768u);
    }

    [[nodiscard]] Predictions route(const Predictions& input,
                                    unsigned regime,
                                    unsigned bit_index) const noexcept {
        Predictions output{};
        const auto& scores = reliability_[regime % RegimeCount][bit_index & 7u];
        for (std::size_t i = 0; i < PredictorCount; ++i) {
            const auto delta = static_cast<std::int32_t>(input[i]) - 32768;
            const auto adjusted = 32768 + static_cast<std::int32_t>(
                (static_cast<std::int64_t>(delta) * scores[i]) / 65535);
            output[i] = static_cast<std::uint16_t>(
                adjusted < 1 ? 1 : (adjusted > 65534 ? 65534 : adjusted));
        }
        return output;
    }

    void update(const Predictions& input, bool bit, unsigned regime,
                unsigned bit_index) noexcept {
        auto& scores = reliability_[regime % RegimeCount][bit_index & 7u];
        const std::int32_t target = bit ? 0 : 65535;
        for (std::size_t i = 0; i < PredictorCount; ++i) {
            const auto error = input[i] > target ? input[i] - target : target - input[i];
            const auto quality = 65535 - static_cast<std::int32_t>(error);
            const auto delta = quality - static_cast<std::int32_t>(scores[i]);
            const auto next = static_cast<std::int32_t>(scores[i]) + delta / 32;
            scores[i] = static_cast<std::uint16_t>(
                next < 1 ? 1 : (next > 65535 ? 65535 : next));
        }
    }

    [[nodiscard]] const auto& reliability() const noexcept { return reliability_; }

private:
    std::array<std::array<std::array<std::uint16_t, PredictorCount>, 8u>,
               RegimeCount> reliability_{};
};

} // namespace paq6next
