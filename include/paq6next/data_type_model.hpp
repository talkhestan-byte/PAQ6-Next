#pragma once

#include "paq6next/compact_adaptive_bit_model.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace paq6next {

// Online, deterministic byte-regime classifier and regime-conditioned bit model.
// It observes only bytes already decoded/encoded, so streaming and chunk boundaries
// cannot change its decisions.
class DataTypeModel final {
public:
    static constexpr std::size_t RegimeCount = 6u;
    static constexpr std::size_t WindowSize = 256u;

    // Regimes: 0=binary/general, 1=prose/text, 2=numeric, 3=structured text,
    // 4=high-byte/UTF-8-heavy, 5=high-entropy/likely precompressed. Classification is heuristic.
    [[nodiscard]] unsigned regime() const noexcept { return regime_; }

    [[nodiscard]] std::uint16_t probability_zero(unsigned bit_index) const noexcept {
        return cells_[cell_index(regime_, bit_index, prefix_)].probability_zero();
    }

    void update(bool bit) noexcept {
        cells_[cell_index(regime_, bit_index_, prefix_)].update(bit);
        prefix_ = static_cast<std::uint8_t>((prefix_ << 1u) | (bit ? 1u : 0u));
        ++bit_index_;
        if (bit_index_ == 8u) {
            observe_byte(prefix_);
            prefix_ = 0u;
            bit_index_ = 0u;
        }
    }

private:
    static constexpr std::size_t PrefixCount = 256u;
    static constexpr std::size_t CellCount = RegimeCount * 8u * PrefixCount;

    [[nodiscard]] static constexpr std::size_t cell_index(
        unsigned regime, unsigned bit_index, std::uint8_t prefix) noexcept {
        return ((static_cast<std::size_t>(regime) * 8u + (bit_index & 7u)) *
                PrefixCount) + prefix;
    }

    static constexpr bool is_printable(std::uint8_t value) noexcept {
        return (value >= 32u && value <= 126u) || value == 9u ||
               value == 10u || value == 13u;
    }
    static constexpr bool is_digit(std::uint8_t value) noexcept {
        return value >= static_cast<std::uint8_t>('0') &&
               value <= static_cast<std::uint8_t>('9');
    }
    static constexpr bool is_structural(std::uint8_t value) noexcept {
        return value == ',' || value == ';' || value == ':' || value == '{' ||
               value == '}' || value == '[' || value == ']' || value == '<' ||
               value == '>' || value == '=' || value == '"' || value == '\'';
    }

    void add_features(std::uint8_t value) noexcept {
        if (frequency_[value]++ == 0u) ++unique_bytes_;
        if (is_printable(value)) ++printable_;
        if (is_digit(value)) ++digits_;
        if (is_structural(value)) ++structural_;
        if (value >= 128u) ++high_bytes_;
        if (value == 0u) ++zero_bytes_;
    }
    void remove_features(std::uint8_t value) noexcept {
        if (--frequency_[value] == 0u) --unique_bytes_;
        if (is_printable(value)) --printable_;
        if (is_digit(value)) --digits_;
        if (is_structural(value)) --structural_;
        if (value >= 128u) --high_bytes_;
        if (value == 0u) --zero_bytes_;
    }

    void observe_byte(std::uint8_t value) noexcept {
        if (sample_count_ == WindowSize) {
            remove_features(window_[window_pos_]);
        } else {
            ++sample_count_;
        }
        window_[window_pos_] = value;
        window_pos_ = (window_pos_ + 1u) % WindowSize;
        add_features(value);
        classify();
    }

    void classify() noexcept {
        const auto n = static_cast<std::uint32_t>(sample_count_);
        if (n < 16u) {
            regime_ = 0u;
            return;
        }
        const auto printable = static_cast<std::uint32_t>(printable_);
        const auto digits = static_cast<std::uint32_t>(digits_);
        const auto structural = static_cast<std::uint32_t>(structural_);
        const auto high = static_cast<std::uint32_t>(high_bytes_);
        const auto zeros = static_cast<std::uint32_t>(zero_bytes_);
        const auto unique = static_cast<std::uint32_t>(unique_bytes_);

        if (n >= 192u && unique * 100u >= n * 55u && printable * 100u < n * 75u) {
            regime_ = 5u;
        } else if (high * 5u >= n || (printable * 100u < n * 55u && high != 0u)) {
            regime_ = 4u;
        } else if (zeros * 32u >= n || printable * 100u < n * 55u) {
            regime_ = 0u;
        } else if (digits * 100u >= n * 35u &&
                   (digits + structural) * 100u >= n * 75u) {
            regime_ = 2u;
        } else if (structural * 100u >= n * 4u && printable * 100u >= n * 70u) {
            regime_ = 3u;
        } else if (printable * 100u >= n * 65u) {
            regime_ = 1u;
        } else {
            regime_ = 0u;
        }
    }

    std::array<CompactAdaptiveBitModel, CellCount> cells_{};
    std::array<std::uint8_t, WindowSize> window_{};
    std::array<std::uint16_t, 256u> frequency_{};
    std::size_t window_pos_{0u};
    std::size_t sample_count_{0u};
    std::size_t printable_{0u};
    std::size_t digits_{0u};
    std::size_t structural_{0u};
    std::size_t high_bytes_{0u};
    std::size_t zero_bytes_{0u};
    std::size_t unique_bytes_{0u};
    std::uint8_t prefix_{0u};
    unsigned bit_index_{0u};
    unsigned regime_{0u};
};

} // namespace paq6next
