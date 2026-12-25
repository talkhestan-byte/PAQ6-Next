#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace paq6next {

// P6NX v1 container: fixed 28-byte little-endian header, arithmetic-coded
// payload, original size and CRC-32 of the uncompressed bytes.
class Archive final {
public:
    [[nodiscard]] static std::vector<std::uint8_t>
    compress(std::span<const std::uint8_t> input);

    // Refuses archives that expand beyond max_output_size (default 1 GiB).
    [[nodiscard]] static std::vector<std::uint8_t>
    decompress(std::span<const std::uint8_t> archive,
               std::uint64_t max_output_size = 1ull << 30u);
};

} // namespace paq6next
