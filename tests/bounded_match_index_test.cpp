#include "paq6next/bounded_match_index.hpp"

#include <cstdint>
#include <iostream>

int main() {
    paq6next::BoundedMatchIndex index;
    for (const auto byte : {std::uint8_t{'A'}, std::uint8_t{'B'}}) {
        if (index.observe(byte).count != 0u) {
            std::cerr << "A key must not be reported before three bytes.\n";
            return 1;
        }
    }
    const std::uint8_t data[] = {'A','B','C','x','A','B','C','y','A','B','C'};
    paq6next::BoundedMatchIndex::Candidates last{};
    for (const auto byte : data) last = index.observe(byte);
    if (last.count == 0u || last.distances[0] != 4u || last.next_bytes[0] != 'y') {
        std::cerr << "Nearest exact three-byte occurrence was not found.\n";
        return 1;
    }
    if (last.count < 2u || last.distances[1] != 8u || last.next_bytes[1] != 'x') {
        std::cerr << "Older exact occurrence was not retained in deterministic order.\n";
        return 1;
    }

    // Hash collisions must never be exposed as matches: candidates are
    // checked against the bytes in the bounded history window.
    const std::uint8_t different[] = {'Q','R','S'};
    paq6next::BoundedMatchIndex collision_check;
    for (const auto byte : different) (void)collision_check.observe(byte);
    const auto fresh = collision_check.observe('!');
    if (fresh.count != 0u) {
        std::cerr << "Unrelated byte sequences produced a false match.\n";
        return 1;
    }
    // A prior key whose successor overlaps the current three-byte key
    // must not be used as a next-symbol prediction.
    paq6next::BoundedMatchIndex overlap_check;
    for (const auto byte : {'A','B','C','A','B','C'}) {
        const auto candidates = overlap_check.observe(static_cast<std::uint8_t>(byte));
        if (overlap_check.bytes_seen() == 6u && candidates.count != 0u) {
            std::cerr << "Overlapping successor was incorrectly accepted.\n";
            return 1;
        }
    }

    return 0;
}
