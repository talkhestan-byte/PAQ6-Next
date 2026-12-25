#include "paq6next/archive.hpp"
#include "paq6next/version.hpp"

#include <charconv>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {
void print_usage() {
    std::cout << "PAQ6-Next " << paq6next::version() << '\n'
              << "Usage:\n"
              << "  paq6next --version\n"
              << "  paq6next c <input-file> <archive.p6nx>\n"
              << "  paq6next d <archive.p6nx> <output-file>\n";
}

void publish_temporary_file(const std::filesystem::path& temporary,
                            const std::filesystem::path& destination) {
    std::error_code error;
    std::filesystem::remove(destination, error);
    error.clear();
    std::filesystem::rename(temporary, destination, error);
    if (error) {
        std::filesystem::remove(temporary);
        throw std::runtime_error("Cannot publish completed output file: " + error.message());
    }
}
}

int main(int argc, char** argv) {
    if (argc == 2 && std::string_view{argv[1]} == "--version") {
        std::cout << "PAQ6-Next " << paq6next::version() << '\n';
        return 0;
    }
    if (argc == 4 && (std::string_view{argv[1]} == "c" ||
                      std::string_view{argv[1]} == "d")) {
        std::filesystem::path input_path{argv[2]};
        std::filesystem::path output_path{argv[3]};
        auto temporary_path = output_path;
        temporary_path += ".paq6next.tmp";
        try {
            if (std::filesystem::absolute(input_path) ==
                std::filesystem::absolute(output_path))
                throw std::runtime_error("Input and output paths must be different");
            if (std::filesystem::absolute(input_path) ==
                std::filesystem::absolute(temporary_path))
                throw std::runtime_error("Temporary output path conflicts with input file");

            std::error_code ignored;
            std::filesystem::remove(temporary_path, ignored);
            if (std::string_view{argv[1]} == "c") {
                std::ifstream input(input_path, std::ios::binary);
                if (!input) throw std::runtime_error("Cannot open input file");
                const auto original_size = std::filesystem::file_size(input_path);
                std::fstream archive(temporary_path, std::ios::binary | std::ios::in |
                                                       std::ios::out | std::ios::trunc);
                if (!archive) throw std::runtime_error("Cannot create temporary archive");
                paq6next::Archive::compress(input, archive);
                archive.close();
                if (!archive) throw std::runtime_error("Failed to close temporary archive");
                publish_temporary_file(temporary_path, output_path);
                std::cout << "Stream-compressed " << original_size << " bytes into "
                          << std::filesystem::file_size(output_path) << " bytes.\n";
            } else {
                std::ifstream archive(input_path, std::ios::binary);
                if (!archive) throw std::runtime_error("Cannot open archive file");
                std::ofstream output(temporary_path, std::ios::binary | std::ios::trunc);
                if (!output) throw std::runtime_error("Cannot create temporary output file");
                std::uint64_t max_output_size = 1ull << 30u;\n                if (argc == 5) {\n                    const std::string_view limit_text{argv[4]};\n                    const auto parsed = std::from_chars(limit_text.data(),\n                        limit_text.data() + limit_text.size(), max_output_size);\n                    if (parsed.ec != std::errc{} || parsed.ptr != limit_text.data() + limit_text.size())\n                        throw std::runtime_error("Invalid maximum output size");\n                }\n                paq6next::Archive::decompress(archive, output, max_output_size);
                output.close();
                if (!output) throw std::runtime_error("Failed to close extracted output file");
                publish_temporary_file(temporary_path, output_path);
                std::cout << "Stream-extracted "
                          << std::filesystem::file_size(output_path) << " bytes.\n";
            }
            return 0;
        } catch (const std::exception& error) {
            std::error_code ignored;
            std::filesystem::remove(temporary_path, ignored);
            std::cerr << "Error: " << error.what() << '\n';
            return 1;
        }
    }
    print_usage();
    return argc == 1 ? 0 : 2;
}
