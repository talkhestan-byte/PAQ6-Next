#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace paq6next {

// Multi-candidate rolling match predictor. For each three-byte context it
// remembers four recent occurrences and votes using their following bytes.
// The predictor is byte-history based and does not emit LZ references.
class MultiCandidateMatchModel final {
public:
    MultiCandidateMatchModel() : table_(TableSize) { cached_key_ = key(); }

    [[nodiscard]] std::uint16_t probability_zero(unsigned bit) const noexcept {
        if (candidate_count_ == 0u || vote_total_ == 0u) return 32768u;
        const auto difference = static_cast<int>(zero_votes_) - static_cast<int>(one_votes_);
        const auto magnitude = static_cast<std::uint32_t>(difference < 0 ? -difference : difference);
        const auto strength = static_cast<std::uint16_t>(
            (magnitude * 7000u / vote_total_) > 15000u ? 15000u
                : (magnitude * 7000u / vote_total_));
        const auto mask = static_cast<std::uint8_t>(1u << (7u - (bit & 7u)));
        const bool zero = (candidate_votes_zero_mask_ & mask) != 0u;
        return zero ? static_cast<std::uint16_t>(32768u + strength)
                    : static_cast<std::uint16_t>(32768u - strength);
    }

    void update(bool value) noexcept {
        current_ = static_cast<std::uint8_t>((current_ << 1u) | (value ? 1u : 0u));
        if (++bits_ != 8u) return;
        history_[position_ & HistoryMask] = current_;
        ++position_;
        current_ = 0u;
        bits_ = 0u;
        refresh();
    }

private:
    static constexpr std::size_t HistorySize = 1u << 16u;
    static constexpr std::size_t HistoryMask = HistorySize - 1u;
    static constexpr std::size_t TableSize = 1u << 15u;
    struct Entry {
        std::array<std::uint64_t, 4u> positions{};
        std::uint8_t count{0u};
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

    void refresh() noexcept {
        candidate_count_ = 0u;
        zero_votes_ = 0u;
        one_votes_ = 0u;
        vote_total_ = 0u;
        candidate_votes_zero_mask_ = 0u;
        if (position_ >= 3u) {
            auto& entry = table_[key()];
            for (std::size_t i = 0; i < entry.count; ++i) {
                const auto source = entry.positions[i] + 3u;
                const auto distance = position_ - source;
                if (distance == 0u || distance > HistorySize) continue;
                const auto predicted = history_[source & HistoryMask];
                const auto weight = static_cast<std::uint32_t>(5u - i);
                ++candidate_count_;
                vote_total_ += weight;
                for (unsigned bit = 0; bit < 8u; ++bit) {
                    const bool is_zero = ((predicted >> (7u - bit)) & 1u) == 0u;
                    if (is_zero) {
                        zero_votes_ += weight;
                        candidate_votes_zero_mask_ |= static_cast<std::uint8_t>(1u << (7u - bit));
                    } else {
                        one_votes_ += weight;
                        candidate_votes_zero_mask_ &= static_cast<std::uint8_t>(~(1u << (7u - bit)));
                    }
                }
            }
            for (std::size_t i = std::min<std::size_t>(entry.count, 3u); i > 0u; --i)
                entry.positions[i] = entry.positions[i - 1u];
            entry.positions[0] = position_ - 3u;
            if (entry.count < 4u) ++entry.count;
        }
        cached_key_ = position_ >= 3u ? key() : 0u;
    }

    std::array<std::uint8_t, HistorySize> history_{};
    std::vector<Entry> table_;
    std::size_t cached_key_{0u};
    std::uint64_t position_{0u};
    std::uint8_t current_{0u};
    std::uint8_t candidate_count_{0u};
    std::uint32_t zero_votes_{0u};
    std::uint32_t one_votes_{0u};
    std::uint32_t vote_total_{0u};
    std::uint8_t candidate_votes_zero_mask_{0u};
    unsigned bits_{0u};
};

} // namespace paq6next
