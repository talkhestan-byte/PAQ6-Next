#pragma once

#include "paq6next/compact_adaptive_bit_model.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace paq6next {

// Numeric-field specialist. Context combines the previous two bytes, delimiter
// class, and saturated digit-run length/position. It is byte-oriented and deterministic.
class NumericFieldModel final {
public:
    NumericFieldModel() : cells_(ContextCount * 8u) { cached_ = context_key(); }

    [[nodiscard]] std::uint16_t probability_zero(unsigned bit) const noexcept {
        return cells_[cached_ * 8u + (bit & 7u)].probability_zero();
    }

    void update(bool value) noexcept {
        cells_[cached_ * 8u + bits_].update(value);
        current_ = static_cast<std::uint8_t>((current_ << 1u) | (value ? 1u : 0u));
        if (++bits_ != 8u) return;

        if (is_digit(current_)) {
            if (digit_run_ < 31u) ++digit_run_;
            if (field_position_ < 31u) ++field_position_;
        } else {
            digit_run_ = 0u;
            field_position_ = (current_ == '.' || current_ == ',' ||
                               current_ == '-' || current_ == '+' ||
                               current_ == ':' || current_ == ';') ? 1u : 0u;
            delimiter_class_ = classify_delimiter(current_);
        }

        previous2_ = previous1_;
        previous1_ = current_;
        current_ = 0u;
        bits_ = 0u;
        cached_ = context_key();
    }

private:
    static constexpr std::size_t ContextCount = 1u << 12u;

    [[nodiscard]] static bool is_digit(std::uint8_t c) noexcept {
        return c >= '0' && c <= '9';
    }
    [[nodiscard]] static std::uint8_t classify_delimiter(std::uint8_t c) noexcept {
        if (c == '.' || c == ',') return 1u;
        if (c == '-' || c == '+') return 2u;
        if (c == 'e' || c == 'E') return 3u;
        if (c == ':' || c == ';') return 4u;
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') return 5u;
        return 0u;
    }
    [[nodiscard]] std::size_t context_key() const noexcept {
        std::uint32_t h = static_cast<std::uint32_t>(previous2_) * 0x9E3779B1u;
        h ^= static_cast<std::uint32_t>(previous1_) * 0x85EBCA6Bu;
        h ^= static_cast<std::uint32_t>(digit_run_) * 0xC2B2AE35u;
        h ^= static_cast<std::uint32_t>(field_position_) * 0x27D4EB2Fu;
        h ^= static_cast<std::uint32_t>(delimiter_class_) * 0x165667B1u;
        h ^= h >> 16u;
        return static_cast<std::size_t>(h & (ContextCount - 1u));
    }

    std::vector<CompactAdaptiveBitModel> cells_;
    std::size_t cached_{0u};
    std::uint8_t previous2_{0u};
    std::uint8_t previous1_{0u};
    std::uint8_t current_{0u};
    std::uint8_t digit_run_{0u};
    std::uint8_t field_position_{0u};
    std::uint8_t delimiter_class_{0u};
    unsigned bits_{0u};
};

} // namespace paq6next
