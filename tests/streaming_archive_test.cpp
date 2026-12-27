#include "paq6next/archive.hpp"
#include <algorithm>
#include <cstdint>
#include <iostream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <vector>

int main() {
    std::vector<std::uint8_t> input(350000u);
    std::mt19937 rng(0x5354524Du);
    for (auto& byte : input) byte=static_cast<std::uint8_t>(rng()&0xFFu);

    const auto reference=paq6next::Archive::compress(input);
    std::string source(reinterpret_cast<const char*>(input.data()),input.size());
    std::istringstream input_stream(source,std::ios::in|std::ios::binary);
    std::stringstream archive_stream(std::ios::in|std::ios::out|std::ios::binary);
    std::uint64_t compressed_progress = 0u;
    paq6next::Archive::compress(input_stream, archive_stream,
        [&](std::uint64_t done, std::uint64_t total) {
            if (total != 0u || done < compressed_progress) throw std::runtime_error("Invalid compression progress");
            compressed_progress = done;
        });
    if (compressed_progress != input.size()) {
        std::cerr << "Compression progress did not reach the input size.\\n"; return 1;
    }
    const auto streamed=archive_stream.str();
    if (streamed.size() < 6u || static_cast<unsigned char>(streamed[4]) != 13u || streamed[5] != 0) {
        std::cerr << "Streaming writer did not emit P6NX v13.\\n"; return 1;
    }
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

    std::istringstream archive_input(streamed,std::ios::in|std::ios::binary);
    std::ostringstream extracted(std::ios::out|std::ios::binary);
    std::uint64_t extracted_progress = 0u;
    paq6next::Archive::decompress(archive_input, extracted, 1ull << 30u,
        [&](std::uint64_t done, std::uint64_t total) {
            if (total != input.size() || done < extracted_progress) throw std::runtime_error("Invalid extraction progress");
            extracted_progress = done;
        });
    if (extracted_progress != input.size()) {
        std::cerr << "Extraction progress did not reach the output size.\\n"; return 1;
    }
    if (extracted.str()!=source) {
        std::cerr<<"Streaming archive extraction differs from source.\\n"; return 1;
    }

    bool rejected_truncated=false;
    try {
        std::istringstream short_archive(streamed.substr(0,streamed.size()-1u),
                                         std::ios::in|std::ios::binary);
        std::ostringstream discarded(std::ios::out|std::ios::binary);
        paq6next::Archive::decompress(short_archive,discarded);
    } catch (const std::exception&) { rejected_truncated=true; }
    if (!rejected_truncated) {
        std::cerr<<"Streaming extraction accepted a truncated payload.\\n"; return 1;
    }

    auto damaged=streamed;
    damaged[24]^=1;
    bool rejected_checksum=false;
    try {
        std::istringstream damaged_archive(damaged,std::ios::in|std::ios::binary);
        std::ostringstream discarded(std::ios::out|std::ios::binary);
        paq6next::Archive::decompress(damaged_archive,discarded);
    } catch (const std::exception&) { rejected_checksum=true; }
    if (!rejected_checksum) {
        std::cerr<<"Streaming extraction accepted a bad checksum.\\n"; return 1;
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
