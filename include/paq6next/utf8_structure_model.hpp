#pragma once

#include "paq6next/compact_adaptive_bit_model.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace paq6next {

// UTF-8 byte-structure specialist. It tracks expected continuation bytes,
// continuation position and lead-byte class without decoding Unicode code points.
class Utf8StructureModel final {
public:
    Utf8StructureModel() : cells_(ContextCount * 8u) { cached_ = context_key(); }

    [[nodiscard]] std::uint16_t probability_zero(unsigned bit) const noexcept {
        return cells_[cached_ * 8u + (bit & 7u)].probability_zero();
    }

    void update(bool value) noexcept {
        cells_[cached_ * 8u + bits_].update(value);
        current_ = static_cast<std::uint8_t>((current_ << 1u) | (value ? 1u : 0u));
        if (++bits_ != 8u) return;

        if (expected_ == 0u) {
            if (current_ >= 0xC2u && current_ <= 0xDFu) {
                expected_ = 1u; lead_class_ = 1u;
            } else if (current_ >= 0xE0u && current_ <= 0xEFu) {
                expected_ = 2u; lead_class_ = 2u;
            } else if (current_ >= 0xF0u && current_ <= 0xF4u) {
                expected_ = 3u; lead_class_ = 3u;
            } else {
                lead_class_ = current_ < 0x80u ? 0u : 4u;
            }
            continuation_position_ = 0u;
        } else if ((current_ & 0xC0u) == 0x80u) {
            --expected_;
            if (continuation_position_ < 3u) ++continuation_position_;
        } else {
            expected_ = 0u;
            continuation_position_ = 0u;
            lead_class_ = 4u;
        }

        previous_class_ = classify(current_);
        current_ = 0u;
        bits_ = 0u;
        cached_ = context_key();
    }

private:
    static constexpr std::size_t ContextCount = 1u << 11u;

    [[nodiscard]] static std::uint8_t classify(std::uint8_t c) noexcept {
        if (c < 0x80u) return 0u;
        if ((c & 0xC0u) == 0x80u) return 1u;
        if ((c & 0xE0u) == 0xC0u) return 2u;
        if ((c & 0xF0u) == 0xE0u) return 3u;
        if ((c & 0xF8u) == 0xF0u) return 4u;
        return 5u;
    }
    [[nodiscard]] std::size_t context_key() const noexcept {
        std::uint32_t h = static_cast<std::uint32_t>(expected_) * 0x9E3779B1u;
        h ^= static_cast<std::uint32_t>(continuation_position_) * 0x85EBCA6Bu;
        h ^= static_cast<std::uint32_t>(lead_class_) * 0xC2B2AE35u;
        h ^= static_cast<std::uint32_t>(previous_class_) * 0x27D4EB2Fu;
        h ^= h >> 16u;
        return static_cast<std::size_t>(h & (ContextCount - 1u));
    }

    std::vector<CompactAdaptiveBitModel> cells_;
    std::size_t cached_{0u};
    std::uint8_t current_{0u};
    std::uint8_t expected_{0u};
    std::uint8_t continuation_position_{0u};
    std::uint8_t lead_class_{0u};
    std::uint8_t previous_class_{0u};
    unsigned bits_{0u};
};

} // namespace paq6next
