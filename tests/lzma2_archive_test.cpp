#include "paq6next/archive.hpp"
#include <cstdint>
#include <algorithm>
#include <sstream>
#include <string>
#include <iostream>
#include <random>
#include <stdexcept>
#include <vector>

int main() {
    try {
        std::vector<std::uint8_t> source(180000);
        std::mt19937 rng(0x563134u);
        for (auto& b : source) b = static_cast<std::uint8_t>(rng() % 17u);
        const auto archive = paq6next::Archive::compress(source, paq6next::ArchiveCodec::Lzma2);
        if (archive.size() < 28 || archive[4] != 14u || archive[5] != 0u)
            throw std::runtime_error("LZMA2 archive did not use P6NX v14");
        if ((archive[6] & 0xFFu) != 1u)
            throw std::runtime_error("P6NX v14 codec metadata is incorrect");
        if (paq6next::Archive::decompress(archive) != source)
            throw std::runtime_error("P6NX v14 in-memory round trip failed");
        const std::string packed(reinterpret_cast<const char*>(archive.data()), archive.size());
        std::istringstream input(packed, std::ios::in | std::ios::binary);
        std::ostringstream output(std::ios::out | std::ios::binary);
        paq6next::Archive::decompress(input, output);
        const auto restored = output.str();
        if (restored.size() != source.size() ||
            !std::equal(restored.begin(), restored.end(), source.begin(),
                [](char a, std::uint8_t b) { return static_cast<std::uint8_t>(a) == b; }))
            throw std::runtime_error("P6NX v14 streaming decode failed");
        auto damaged = archive;
        damaged[6] = 2u;
        bool rejected = false;
        try { (void)paq6next::Archive::decompress(damaged); }
        catch (const std::exception&) { rejected = true; }
        if (!rejected) throw std::runtime_error("Invalid v14 codec metadata was accepted");
        std::cout << "P6NX v14 LZMA2 archive tests passed.\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
