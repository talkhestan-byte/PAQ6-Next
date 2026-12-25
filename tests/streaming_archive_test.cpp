#include "paq6next/archive.hpp"
#include <algorithm>
#include <cstdint>
#include <iostream>
#include <random>
#include <sstream>
#include <vector>

int main() {
    std::vector<std::uint8_t> input(350000u);
    std::mt19937 rng(0x5354524Du);
    for (auto& byte : input) byte=static_cast<std::uint8_t>(rng()&0xFFu);

    const auto reference=paq6next::Archive::compress(input);
    std::string source(reinterpret_cast<const char*>(input.data()),input.size());
    std::istringstream input_stream(source,std::ios::in|std::ios::binary);
    std::stringstream archive_stream(std::ios::in|std::ios::out|std::ios::binary);
    paq6next::Archive::compress(input_stream,archive_stream);
    const auto streamed=archive_stream.str();
    if (streamed.size()!=reference.size() ||
        !std::equal(reference.begin(),reference.end(),
                    reinterpret_cast<const std::uint8_t*>(streamed.data()))) {
        std::cerr<<"Chunked archive differs from the original single-buffer output.\n";
        return 1;
    }
    const auto restored=paq6next::Archive::decompress(
        std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(streamed.data()),streamed.size()));
    if (restored!=input) {
        std::cerr<<"Chunked archive round-trip failed.\n"; return 1;
    }

    std::istringstream empty_input(std::string{},std::ios::in|std::ios::binary);
    std::stringstream empty_archive(std::ios::in|std::ios::out|std::ios::binary);
    paq6next::Archive::compress(empty_input,empty_archive);
    const auto empty_text=empty_archive.str();
    const auto empty_result=paq6next::Archive::decompress(
        std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(empty_text.data()),empty_text.size()));
    if (!empty_result.empty()) {
        std::cerr<<"Empty streaming archive round-trip failed.\n"; return 1;
    }
    std::cout<<"Streaming archive compression tests passed.\n";
    return 0;
}
