#include "paq6next/archive.hpp"

#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
bool round_trip(const std::vector<std::uint8_t>& input, const char* label) {
    const auto packed = paq6next::Archive::compress(input);
    const auto restored = paq6next::Archive::decompress(packed);
    if (restored != input) {
        std::cerr << "Archive round-trip failed: " << label << '\n';
        return false;
    }
    return true;
}
template <typename F>
bool must_throw(F&& action, const char* label) {
    try { action(); }
    catch (const std::exception&) { return true; }
    std::cerr << "Expected archive rejection: " << label << '\n';
    return false;
}
}

int main() {
    if (!round_trip({}, "empty input")) return 1;

    std::vector<std::uint8_t> repeated(8192u, 0x41u);
    if (!round_trip(repeated, "repeated bytes")) return 1;

    std::vector<std::uint8_t> sequence(4096u);
    for (std::size_t i = 0; i < sequence.size(); ++i)
        sequence[i] = static_cast<std::uint8_t>(i & 0xFFu);
    if (!round_trip(sequence, "byte sequence")) return 1;

    auto packed = paq6next::Archive::compress(repeated);
    if (!must_throw([&] { (void)paq6next::Archive::decompress(
            std::span<const std::uint8_t>{packed}.first(10u)); }, "truncated header")) return 1;

    auto bad_magic = packed;
    bad_magic[0] ^= 0xFFu;
    if (!must_throw([&] { (void)paq6next::Archive::decompress(bad_magic); },
                    "invalid signature")) return 1;

    auto bad_version = packed;
    bad_version[4] = 2u;
    if (!must_throw([&] { (void)paq6next::Archive::decompress(bad_version); },
                    "unsupported version")) return 1;

    if (!must_throw([&] { (void)paq6next::Archive::decompress(packed, 100u); },
                    "output limit")) return 1;

    auto damaged_checksum = packed;
    damaged_checksum[24] ^= 0x01u;
    if (!must_throw([&] { (void)paq6next::Archive::decompress(damaged_checksum); },
                    "checksum mismatch")) return 1;

    std::cout << "P6NX archive tests passed.\n";
    return 0;
}
