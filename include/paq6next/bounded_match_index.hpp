#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace paq6next {

// Experimental, deterministic three-byte match index for the PAQ6-Next X
// encoder. It only indexes prior occurrences; it does not alter P6NX v12.
class BoundedMatchIndex final {
public:
    static constexpr std::size_t WindowSize = 1u << 20u;
    static constexpr std::size_t BucketCount = 1u << 16u;
    static constexpr std::size_t CandidatesPerBucket = 4u;
    static constexpr std::uint64_t InvalidPosition = std::numeric_limits<std::uint64_t>::max();

    struct Candidates {
        std::array<std::uint32_t, CandidatesPerBucket> distances{};
        std::array<std::uint8_t, CandidatesPerBucket> next_bytes{};
        std::uint8_t count{0u};
    };

    // Appends one byte. Once a three-byte key is available, returns up to
    // four most-recent exact prior occurrences, nearest first, then indexes it.
    [[nodiscard]] Candidates observe(std::uint8_t byte) noexcept {
        history_[static_cast<std::size_t>(position_ & WindowMask)] = byte;
        ++position_;
        Candidates result{};
        if (position_ < 3u) return result;

        const auto start = position_ - 3u;
        const auto key = key_at(start);
        auto& bucket = buckets_[hash(key)];
        for (const auto candidate : bucket) {
            if (candidate == InvalidPosition || candidate >= start) continue;
            const auto distance = start - candidate;
            if (distance > WindowSize - 3u || distance > std::numeric_limits<std::uint32_t>::max()) continue;
            if (key_at(candidate) != key) continue;
            const auto successor = candidate + 3u;
            // The successor must be strictly before the current key. Otherwise
            // it belongs to the bytes already observed for this key, not to a
            // prior occurrence's next symbol and is not a valid prediction.
            if (successor >= start) continue;
            result.distances[result.count] = static_cast<std::uint32_t>(distance);
            result.next_bytes[result.count] = history_[static_cast<std::size_t>(successor & WindowMask)];
            ++result.count;
        }

        for (std::size_t i = CandidatesPerBucket - 1u; i > 0u; --i)
            bucket[i] = bucket[i - 1u];
        bucket[0] = start;
        return result;
    }

    [[nodiscard]] std::uint64_t bytes_seen() const noexcept { return position_; }

private:
    static constexpr std::size_t WindowMask = WindowSize - 1u;
    using Bucket = std::array<std::uint64_t, CandidatesPerBucket>;

    [[nodiscard]] std::uint32_t key_at(std::uint64_t start) const noexcept {
        const auto i = static_cast<std::size_t>(start & WindowMask);
        const auto a = history_[i];
        const auto b = history_[(i + 1u) & WindowMask];
        const auto c = history_[(i + 2u) & WindowMask];
        return (static_cast<std::uint32_t>(a) << 16u) |
               (static_cast<std::uint32_t>(b) << 8u) |
               static_cast<std::uint32_t>(c);
    }

    [[nodiscard]] static std::size_t hash(std::uint32_t key) noexcept {
        key ^= key >> 11u;
        key *= 0x9E3779B1u;
        key ^= key >> 16u;
        return static_cast<std::size_t>(key & (BucketCount - 1u));
    }

    std::vector<std::uint8_t> history_ = std::vector<std::uint8_t>(WindowSize, 0u);
    std::vector<Bucket> buckets_ = std::vector<Bucket>(BucketCount, [] {
        Bucket value{};
        value.fill(InvalidPosition);
        return value;
    }());
    std::uint64_t position_{0u};
};

} // namespace paq6next
