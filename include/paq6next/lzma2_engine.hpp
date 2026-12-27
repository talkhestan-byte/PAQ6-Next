#pragma once
#include <cstdint>
#include <span>
#include <vector>
namespace paq6next::lzma2 {
struct Encoded { std::uint8_t properties{}; std::vector<std::uint8_t> bytes; };
// Raw LZMA2 payload. Store 'properties' alongside bytes in the container.
Encoded encode(std::span<const std::uint8_t> input, int level = 7,
               std::uint32_t dictionary_bytes = 64u * 1024u * 1024u);
// Decode exactly expected_size bytes, enforcing max_output_bytes before allocation.
std::vector<std::uint8_t> decode(std::uint8_t properties,
    std::span<const std::uint8_t> input, std::uint64_t expected_size,
    std::uint64_t max_output_bytes = 1ull << 30);
} // namespace paq6next::lzma2
