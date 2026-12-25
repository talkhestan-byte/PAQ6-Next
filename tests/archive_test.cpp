#include "paq6next/archive.hpp"
#include "paq6next/adaptive_bit_model.hpp"
#include "paq6next/adaptive_probability_mixer.hpp"
#include "paq6next/arithmetic_coder.hpp"
#include "paq6next/byte_context_model.hpp"
#include "paq6next/run_length_model.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <random>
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

    std::vector<std::uint8_t> random_data(16384u);
    std::mt19937 rng(0x5041364Eu);
    for (auto& byte : random_data) byte = static_cast<std::uint8_t>(rng() & 0xFFu);
    if (!round_trip(random_data, "deterministic random data")) return 1;

    const auto legacy_archive = make_legacy_v1_archive(repeated);\n    if (paq6next::Archive::decompress(legacy_archive) != repeated) {\n        std::cerr << "Legacy P6NX v1 archive was not decoded correctly.\\n";\n        return 1;\n    }\n\n    auto packed = paq6next::Archive::compress(repeated);
    if (packed[4] != 2u || packed[5] != 0u) {
        std::cerr << "New archives must use P6NX format version 2.\\n";
        return 1;
    }
    if (!must_throw([&] { (void)paq6next::Archive::decompress(
            std::span<const std::uint8_t>{packed}.first(10u)); }, "truncated header")) return 1;

    auto bad_magic = packed;
    bad_magic[0] ^= 0xFFu;
    if (!must_throw([&] { (void)paq6next::Archive::decompress(bad_magic); },
                    "invalid signature")) return 1;

    auto bad_version = packed;
    bad_version[4] = 99u;
    if (!must_throw([&] { (void)paq6next::Archive::decompress(bad_version); },
                    "unsupported version")) return 1;

    auto bad_flags = packed;
    bad_flags[6] = 1u;
    if (!must_throw([&] { (void)paq6next::Archive::decompress(bad_flags); },
                    "unsupported flags")) return 1;

    if (!must_throw([&] { (void)paq6next::Archive::decompress(packed, 100u); },
                    "output limit")) return 1;

    auto damaged_checksum = packed;
    damaged_checksum[24] ^= 0x01u;
    if (!must_throw([&] { (void)paq6next::Archive::decompress(damaged_checksum); },
                    "checksum mismatch")) return 1;

    auto truncated_payload = packed;
    truncated_payload.pop_back();
    if (!must_throw([&] { (void)paq6next::Archive::decompress(truncated_payload); },
                    "truncated payload")) return 1;

    auto trailing_data = packed;
    trailing_data.push_back(0u);
    if (!must_throw([&] { (void)paq6next::Archive::decompress(trailing_data); },
                    "trailing payload data")) return 1;

    auto oversized = packed;
    for (unsigned i = 0; i < 8u; ++i) oversized[8u + i] = 0xFFu;
    if (!must_throw([&] { (void)paq6next::Archive::decompress(oversized, 1u << 20u); },
                    "hostile original size")) return 1;

    // Deterministic mutation smoke-fuzzing with a bounded sample so CI
    // remains fast while exercising header and payload corruption paths.
    for (std::size_t sample = 0; sample < 64u; ++sample) {
        const auto offset = (sample * 7919u) % packed.size();
        const auto bit = static_cast<unsigned>(sample % 8u);
        auto mutated = packed;
        mutated[offset] ^= static_cast<std::uint8_t>(1u << bit);
        try {
            const auto decoded = paq6next::Archive::decompress(mutated, 1u << 20u);
            if (decoded != repeated) {
                std::cerr << "Mutation produced altered output at byte "
                          << offset << ", bit " << bit << '\n';
                return 1;
            }
        } catch (const std::exception&) {
            // Rejection is the expected outcome for damaged archives.
        }
    }

    std::cout << "P6NX archive hardening tests passed.\n";
    return 0;
}
