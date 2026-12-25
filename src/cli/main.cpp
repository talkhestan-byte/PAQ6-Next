#include "paq6next/archive.hpp"
#include "paq6next/version.hpp"

#include <cstdint>
#include <fstream>
#include <filesystem>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {
std::vector<std::uint8_t> read_file(const char* path) {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input) throw std::runtime_error("Cannot open input file");
    const auto end = input.tellg();
    if (end < 0) throw std::runtime_error("Cannot determine input file size");
    const auto size = static_cast<std::uint64_t>(end);
    if (size > static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max()) ||
        size > static_cast<std::uint64_t>(std::numeric_limits<std::streamsize>::max()))
        throw std::length_error("Input file is too large for this build");
    std::vector<std::uint8_t> data(static_cast<std::size_t>(size));
    input.seekg(0, std::ios::beg);
    if (!data.empty() &&
        !input.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(data.size())))
        throw std::runtime_error("Failed while reading input file");
    return data;
}

void write_file(const char* path, const std::vector<std::uint8_t>& data) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) throw std::runtime_error("Cannot create output file");
    if (!data.empty())
        output.write(reinterpret_cast<const char*>(data.data()),
                     static_cast<std::streamsize>(data.size()));
    if (!output) throw std::runtime_error("Failed while writing output file");
}

void print_usage() {
    std::cout << "PAQ6-Next " << paq6next::version() << '\n'
              << "Usage:\n"
              << "  paq6next --version\n"
              << "  paq6next c <input-file> <archive.p6nx>\n"
              << "  paq6next d <archive.p6nx> <output-file>\n";
}
}

int main(int argc, char** argv) {
    if (argc == 2 && std::string_view{argv[1]} == "--version") {
        std::cout << "PAQ6-Next " << paq6next::version() << '\n';
        return 0;
    }
    if (argc == 4 && (std::string_view{argv[1]} == "c" ||
                      std::string_view{argv[1]} == "d")) {
        try {
            if (std::string_view{argv[1]} == "c") {
                if (std::filesystem::absolute(argv[2]) == std::filesystem::absolute(argv[3]))
                    throw std::runtime_error("Input and output paths must be different");
                std::ifstream input(argv[2], std::ios::binary);
                if (!input) throw std::runtime_error("Cannot open input file");
                const auto original_size = std::filesystem::file_size(argv[2]);
                std::fstream archive(argv[3], std::ios::binary | std::ios::in |
                                               std::ios::out | std::ios::trunc);
                if (!archive) throw std::runtime_error("Cannot create output archive");
                paq6next::Archive::compress(input, archive);
                const auto archive_size = std::filesystem::file_size(argv[3]);
                std::cout << "Stream-compressed " << original_size << " bytes into "
                          << archive_size << " bytes.\\n";
            } else {
                const auto input = read_file(argv[2]);
                const auto output = paq6next::Archive::decompress(input);
                write_file(argv[3], output);
                std::cout << "Extracted " << output.size() << " bytes.\\n";
            }
            return 0;
        } catch (const std::exception& error) {
            std::cerr << "Error: " << error.what() << '\n';
            return 1;
        }
    }
    print_usage();
    return argc == 1 ? 0 : 2;
}
