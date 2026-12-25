#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace paq6next {

// Deterministic online expert gate using exponentially-smoothed Brier loss.
// Brier score is a proper scoring rule: it penalizes both wrong predictions
// and unjustified confidence. A predictor is trusted only when its observed
// loss beats the neutral 0.5-probability baseline. State is integer-only so
// encoder and decoder make exactly the same routing decisions.
template <std::size_t PredictorCount, std::size_t RegimeCount>
class AdaptivePredictorRouter final {
public:
    using Predictions = std::array<std::uint16_t, PredictorCount>;

    AdaptivePredictorRouter() noexcept {
        for (auto& regime : reliability_)
            for (auto& bit : regime)
                bit.fill(0u); // cold-start at neutral: no expert is trusted yet
    }

    [[nodiscard]] Predictions route(const Predictions& input,
                                    unsigned regime,
                                    unsigned bit_index) const noexcept {
        Predictions output{};
        const auto& gates = reliability_[regime % RegimeCount][bit_index & 7u];
        for (std::size_t i = 0; i < PredictorCount; ++i) {
            const auto delta = static_cast<std::int32_t>(input[i]) - 32768;
            const auto adjusted = 32768 + static_cast<std::int32_t>(
                (static_cast<std::int64_t>(delta) * gates[i]) / 65535);
            output[i] = static_cast<std::uint16_t>(
                adjusted < 1 ? 1 : (adjusted > 65534 ? 65534 : adjusted));
        }
        return output;
    }

    void update(const Predictions& input, bool bit, unsigned regime,
                unsigned bit_index) noexcept {
        auto& gates = reliability_[regime % RegimeCount][bit_index & 7u];
        const std::uint32_t target = bit ? 0u : 65535u;
        constexpr std::uint32_t NeutralBrier = 16384u; // approximately 0.25 * 65535
        for (std::size_t i = 0; i < PredictorCount; ++i) {
            const auto p = static_cast<std::int32_t>(input[i]);
            const auto error = static_cast<std::uint32_t>(
                p >= static_cast<std::int32_t>(target)
                    ? p - static_cast<std::int32_t>(target)
                    : static_cast<std::int32_t>(target) - p);
            const auto loss = static_cast<std::uint32_t>(
                (static_cast<std::uint64_t>(error) * error) / 65535u);
            const auto prior = static_cast<std::uint32_t>(gates[i]);
            // Store exponentially-smoothed Brier loss in the same 0..65535
            // domain. A zero gate represents an untrained/neutral expert.
            const auto old_loss = NeutralBrier -
                static_cast<std::int32_t>((static_cast<std::uint64_t>(prior) *
                                           NeutralBrier) / 65535u);
            // Fast forgetting on surprise provides a lightweight drift response;
            // successful evidence is accumulated more conservatively.
            const auto divisor = loss > NeutralBrier ? 4 : 32;
            const auto next_loss = static_cast<std::uint32_t>(
                old_loss + (static_cast<std::int32_t>(loss) -
                            static_cast<std::int32_t>(old_loss)) / divisor);
            const auto skill = next_loss >= NeutralBrier
                ? 0u
                : static_cast<std::uint32_t>(
                    (static_cast<std::uint64_t>(NeutralBrier - next_loss) * 65535u) /
                    NeutralBrier);
            gates[i] = static_cast<std::uint16_t>(skill);
        }
    }

    [[nodiscard]] const auto& reliability() const noexcept { return reliability_; }

private:
    // Per-regime, per-bit expert skill gates. Fixed-size state, no allocations.
    std::array<std::array<std::array<std::uint16_t, PredictorCount>, 8u>,
               RegimeCount> reliability_{};
};

} // namespace paq6next
