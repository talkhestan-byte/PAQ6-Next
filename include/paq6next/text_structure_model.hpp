#pragma once

#include "paq6next/compact_adaptive_bit_model.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace paq6next {

// Byte-oriented text-structure predictor. It learns token-internal byte
// positions, token prefixes, previous token identities and separator classes.
// UTF-8 continuation bytes are retained as token bytes; no locale is used.
class TextStructureModel final {
public:
    TextStructureModel() : models_(ContextCount * 8u) { cached_ = key(); }

    [[nodiscard]] std::uint16_t probability_zero(unsigned bit) const noexcept {
        return models_[cached_ * 8u + (bit & 7u)].probability_zero();
    }

    void update(bool value) noexcept {
        models_[cached_ * 8u + bits_].update(value);
        current_ = static_cast<std::uint8_t>((current_ << 1u) | (value ? 1u : 0u));
        if (++bits_ != 8u) return;

        const auto cls = classify(current_);
        if (cls == 0u || cls == 6u) {
            finish_token();
            separator_class_ = cls;
            token_length_ = 0u;
            token_hash_ = FnvOffset;
        } else {
            if (token_length_ == 0u) token_hash_ = FnvOffset;
            token_hash_ ^= fold(current_);
            token_hash_ *= FnvPrime;
            if (token_length_ != 255u) ++token_length_;
            separator_class_ = cls;
        }
        current_ = 0u;
        bits_ = 0u;
        cached_ = key();
    }

private:
    static constexpr std::size_t ContextCount = 1u << 13u;
    static constexpr std::uint32_t FnvOffset = 2166136261u;
    static constexpr std::uint32_t FnvPrime = 16777619u;

    // 0=separator, 1=lowercase/other ASCII letter, 2=digit,
    // 3=underscore, 4=UTF-8 leading byte, 5=UTF-8 continuation,
    // 6=ASCII punctuation.
    [[nodiscard]] static std::uint8_t classify(std::uint8_t c) noexcept {
        if (c >= 0x80u) return (c & 0xC0u) == 0x80u ? 5u : 4u;
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) return 1u;
        if (c >= '0' && c <= '9') return 2u;
        if (c == '_') return 3u;
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') return 0u;
        return 6u;
    }
    [[nodiscard]] static std::uint8_t fold(std::uint8_t c) noexcept {
        return (c >= 'A' && c <= 'Z') ? static_cast<std::uint8_t>(c + ('a' - 'A')) : c;
    }
    void finish_token() noexcept {
        if (token_length_ == 0u) return;
        older_token_ = previous_token_;
        previous_token_ = token_hash_;
        last_token_length_ = token_length_;
    }
    [[nodiscard]] std::size_t key() const noexcept {
        std::uint32_t h = previous_token_ * 0x9E3779B1u;
        h ^= older_token_ * 0x85EBCA6Bu;
        h ^= token_hash_ * 0xC2B2AE35u;
        h ^= static_cast<std::uint32_t>(token_length_) * 0x27D4EB2Fu;
        h ^= static_cast<std::uint32_t>(last_token_length_) * 0x165667B1u;
        h ^= static_cast<std::uint32_t>(separator_class_) * 0xD3A2646Cu;
        h ^= h >> 16u;
        return static_cast<std::size_t>(h & (ContextCount - 1u));
    }

    std::vector<CompactAdaptiveBitModel> models_;
    std::size_t cached_{0u};
    std::uint32_t older_token_{FnvOffset};
    std::uint32_t previous_token_{FnvOffset};
    std::uint32_t token_hash_{FnvOffset};
    std::uint8_t current_{0u};
    std::uint8_t token_length_{0u};
    std::uint8_t last_token_length_{0u};
    std::uint8_t separator_class_{0u};
    unsigned bits_{0u};
};

} // namespace paq6next
