#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace paq6next {

// Rolling-history match continuation predictor. A 3-byte context indexes the
// most recent prior occurrence; its following byte is fetched from a bounded
// 64 KiB ring. Confidence tracks repeated successor agreement. This predicts
// copy continuations without emitting LZ references, so the archive remains
// an arithmetic-coded P6NX stream.
class MatchContinuationModel final {
public:
    MatchContinuationModel() noexcept { context_key_ = key(); }

    [[nodiscard]] std::uint16_t probability_zero(unsigned bit) const noexcept {
        if (!candidate_valid_ || confidence_ == 0u) return 32768u;
        const bool zero = ((candidate_byte_ >> (7u - (bit & 7u))) & 1u) == 0u;
        const auto strength = static_cast<std::uint16_t>(
            static_cast<std::uint32_t>(confidence_) * 1700u);
        return zero ? static_cast<std::uint16_t>(32768u + strength)
                    : static_cast<std::uint16_t>(32768u - strength);
    }

    void update(bool value) noexcept {
        current_ = static_cast<std::uint8_t>((current_ << 1u) | (value ? 1u : 0u));
        if (++bits_ != 8u) return;

        const auto actual = current_;
        if (candidate_valid_) {
            if (actual == candidate_byte_) {
                if (confidence_ < 19u) ++confidence_;
            } else {
                confidence_ = confidence_ > 2u
                    ? static_cast<std::uint8_t>(confidence_ - 2u) : 0u;
            }
        }

        if (position_ >= 3u) {
            auto& entry = table_[context_key_];
            if (entry.valid) {
                const auto source = static_cast<std::uint32_t>(entry.context_start + 3u);
                const auto distance = static_cast<std::uint32_t>(position_ - source);
                if (distance != 0u && distance <= HistorySize) {
                    candidate_byte_ = history_[source & HistoryMask];
                    candidate_valid_ = true;
                    if (entry.successor == candidate_byte_) {
                        if (entry.confidence < 15u) ++entry.confidence;
                    } else {
                        entry.successor = candidate_byte_;
                        entry.confidence = 1u;
                    }
                    confidence_ = entry.confidence;
                } else {
                    candidate_valid_ = false;
                    confidence_ = 0u;
                }
            } else {
                candidate_valid_ = false;
                confidence_ = 0u;
            }
            entry.context_start = static_cast<std::uint32_t>(position_ - 3u);
            entry.successor = actual;
            entry.valid = true;
            if (entry.confidence == 0u) entry.confidence = 1u;
        } else {
            candidate_valid_ = false;
            confidence_ = 0u;
        }

        history_[position_ & HistoryMask] = actual;
        ++position_;
        current_ = 0u;
        bits_ = 0u;
        context_key_ = key();
    }

private:
    static constexpr std::size_t HistorySize = 1u << 16u;
    static constexpr std::size_t HistoryMask = HistorySize - 1u;
    static constexpr std::size_t TableSize = 1u << 16u;
    struct Entry {
        std::uint32_t context_start{0u};
        std::uint8_t successor{0u};
        std::uint8_t confidence{0u};
        bool valid{false};
    };

    [[nodiscard]] std::size_t key() const noexcept {
        const auto a = history_[(position_ - 3u) & HistoryMask];
        const auto b = history_[(position_ - 2u) & HistoryMask];
        const auto c = history_[(position_ - 1u) & HistoryMask];
        std::uint32_t h = (static_cast<std::uint32_t>(a) * 0x1E35A7BDu) ^
                          (static_cast<std::uint32_t>(b) * 0x9E3779B1u) ^
                          (static_cast<std::uint32_t>(c) * 0x85EBCA6Bu);
        return static_cast<std::size_t>((h ^ (h >> 16u)) & (TableSize - 1u));
    }

    std::array<std::uint8_t, HistorySize> history_{};
    std::array<Entry, TableSize> table_{};
    std::size_t context_key_{0u};
    std::uint64_t position_{0u};
    std::uint8_t current_{0u};
    std::uint8_t candidate_byte_{0u};
    std::uint8_t confidence_{0u};
    unsigned bits_{0u};
    bool candidate_valid_{false};
};

} // namespace paq6next
