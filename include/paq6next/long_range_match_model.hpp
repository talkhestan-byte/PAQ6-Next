#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace paq6next {

// Hashed long-range byte matcher. A 3-byte history key remembers the most
// recently observed successor and grows confidence when that successor repeats.
class LongRangeMatchModel final {
public:
    LongRangeMatchModel() noexcept { cached_context_ = context_key(); }
    [[nodiscard]] std::uint16_t probability_zero(unsigned bit_index) const noexcept {
        const auto& entry = table_[cached_context_];
        if (entry.confidence == 0u) return 32768u;
        const bool predicts_zero = ((entry.value >> (7u - bit_index)) & 1u) == 0u;
        const auto strength = static_cast<std::uint16_t>(entry.confidence * 1500u);
        return predicts_zero
            ? static_cast<std::uint16_t>(32768u + strength)
            : static_cast<std::uint16_t>(32768u - strength);
    }

    void update(bool bit) noexcept {
        current_byte_ = static_cast<std::uint8_t>((current_byte_ << 1u) | (bit ? 1u : 0u));
        if (++bits_in_byte_ != 8u) return;

        auto& entry = table_[cached_context_];
        if (entry.confidence == 0u || entry.value != current_byte_) {
            entry.value = current_byte_;
            entry.confidence = 1u;
        } else if (entry.confidence < 21u) {
            ++entry.confidence;
        }

        history_[0] = history_[1];
        history_[1] = history_[2];
        history_[2] = current_byte_;
        current_byte_ = 0u;
        bits_in_byte_ = 0u;
        cached_context_ = context_key();
    }

private:
    struct Entry {
        std::uint8_t value{0u};
        std::uint8_t confidence{0u};
    };

    [[nodiscard]] std::size_t context_key() const noexcept {
        const std::uint32_t h = (static_cast<std::uint32_t>(history_[0]) * 0x1E35A7BDu) ^
                                (static_cast<std::uint32_t>(history_[1]) * 0x9E3779B1u) ^
                                (static_cast<std::uint32_t>(history_[2]) * 0x85EBCA6Bu);
        return static_cast<std::size_t>((h ^ (h >> 16u)) & 0xFFFFu);
    }

    std::array<Entry, 65536u> table_{};
    std::size_t cached_context_{0u};
    std::array<std::uint8_t, 3u> history_{};
    std::uint8_t current_byte_{0u};
    unsigned bits_in_byte_{0u};
};

} // namespace paq6next
