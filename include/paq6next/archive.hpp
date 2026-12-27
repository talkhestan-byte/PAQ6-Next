#pragma once

#include <cstdint>
#include <span>
#include <vector>
#include <istream>
#include <iostream>
#include <functional>

namespace paq6next {

enum class ArchiveCodec : std::uint8_t { Paq6Next = 0, Lzma2 = 1 };

class Archive final {
public:
    using ProgressCallback = std::function<void(std::uint64_t processed, std::uint64_t total)>;
    [[nodiscard]] static std::vector<std::uint8_t>
    compress(std::span<const std::uint8_t> input);
    // Explicit codec selection writes a version-14 archive with codec metadata.
    [[nodiscard]] static std::vector<std::uint8_t>
    compress(std::span<const std::uint8_t> input, ArchiveCodec codec);

    // Streaming compression writes the current P6NX version. The output stream must support seekp so the
    // fixed P6NX header can be finalized after the payload and CRC are known.
    static void compress(std::istream& input, std::iostream& output,
                         ProgressCallback progress = {});

    // Refuses archives that expand beyond max_output_size (default 1 GiB).
    [[nodiscard]] static std::vector<std::uint8_t>
    decompress(std::span<const std::uint8_t> archive,
               std::uint64_t max_output_size = 1ull << 30u);

    // Streaming extraction supports P6NX v1-v14, including legacy PAQ versions and LZMA2 v14.
    static void decompress(std::istream& input, std::ostream& output,
                           std::uint64_t max_output_size = 1ull << 30u,
                           ProgressCallback progress = {});
};

} // namespace paq6next
