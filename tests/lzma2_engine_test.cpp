#include "paq6next/lzma2_engine.hpp"
#include <cstdint>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
template<class F> void must_throw(F&& f, const char* message) {
    bool rejected = false;
    try { f(); } catch (...) { rejected = true; }
    require(rejected, message);
}
void round_trip(const std::vector<std::uint8_t>& source, const char* label) {
    const auto packed = paq6next::lzma2::encode(source, 5, 1u << 20);
    const auto restored = paq6next::lzma2::decode(
        packed.properties, packed.bytes, source.size(), source.size());
    require(restored == source, label);
    require(packed.properties <= 40, "encoder emitted invalid LZMA2 properties");

    auto truncated = packed.bytes;
    require(!truncated.empty(), "encoder emitted an empty LZMA2 stream");
    truncated.pop_back();
    must_throw([&] {
        (void)paq6next::lzma2::decode(packed.properties, truncated, source.size(), source.size());
    }, "truncated stream accepted");

    auto trailing = packed.bytes;
    trailing.push_back(0);
    must_throw([&] {
        (void)paq6next::lzma2::decode(packed.properties, trailing, source.size(), source.size());
    }, "stream with trailing garbage accepted");
}
}

int main() {
    try {
        std::vector<std::uint8_t> patterned(256u * 1024u);
        for (std::size_t i = 0; i < patterned.size(); ++i)
            patterned[i] = static_cast<std::uint8_t>((i / 97u) % 13u);
        round_trip(patterned, "patterned round trip mismatch");

        std::vector<std::uint8_t> incompressible(256u * 1024u);
        std::mt19937 rng(0x5041364Eu);
        for (auto& byte : incompressible) byte = static_cast<std::uint8_t>(rng());
        round_trip(incompressible, "incompressible round trip mismatch");

        round_trip({}, "empty input round trip mismatch");

        const auto packed = paq6next::lzma2::encode(patterned, 5, 1u << 20);
        must_throw([&] {
            (void)paq6next::lzma2::decode(packed.properties, packed.bytes,
                                          patterned.size(), patterned.size() - 1);
        }, "output limit ignored");
        must_throw([&] {
            (void)paq6next::lzma2::decode(41, packed.bytes, patterned.size(), patterned.size());
        }, "invalid properties accepted");
        must_throw([&] {
            (void)paq6next::lzma2::encode(patterned, 10, 1u << 20);
        }, "invalid encoder level accepted");
        must_throw([&] {
            (void)paq6next::lzma2::encode(patterned, 5, 1024);
        }, "undersized dictionary accepted");

        std::cout << "LZMA2 tests passed; patterned payload="
                  << packed.bytes.size() << " bytes\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
