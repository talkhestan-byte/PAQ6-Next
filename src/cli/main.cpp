#include "paq6next/archive.hpp"
#include "paq6next/version.hpp"

#include <charconv>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <vector>
#include <stdexcept>
#include <string_view>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {
void print_usage() {
    std::cout << "PAQ6-Next " << paq6next::version() << '\n'
              << "Usage:\n"
              << "  paq6next --version\n"
              << "  paq6next c <input-file> <archive.p6nx> [--codec paq|lzma2]\n"
              << "  paq6next d <archive.p6nx> <output-file> [max-output-bytes]\n";
}

void publish_temporary_file(const std::filesystem::path& temporary,
                            const std::filesystem::path& destination) {
#ifdef _WIN32
    // Replace the destination in one filesystem operation. Both paths are
    // siblings, so they remain on the same volume.
    if (!MoveFileExW(temporary.c_str(), destination.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        const auto error = GetLastError();
        throw std::runtime_error(
            "Cannot publish completed output file (Windows error " +
            std::to_string(error) + ")");
    }
#else
    std::error_code error;
    std::filesystem::rename(temporary, destination, error);
    if (error) {
        throw std::runtime_error("Cannot publish completed output file: " + error.message());
    }
#endif
}
}

std::vector<std::uint8_t> read_file_bounded(const std::filesystem::path& path,
                                            std::uint64_t max_bytes = 1ull << 30u) {
    const auto size = std::filesystem::file_size(path);
    if (size > max_bytes || size > static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max()))
        throw std::runtime_error("LZMA2 input exceeds the 1 GiB in-memory safety limit");
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    std::ifstream input(path, std::ios::binary);
    if (!input) throw std::runtime_error("Cannot open input file");
    if (!bytes.empty() && !input.read(reinterpret_cast<char*>(bytes.data()),
                                      static_cast<std::streamsize>(bytes.size())))
        throw std::runtime_error("Cannot read complete input file");
    return bytes;
}
}

int main(int argc, char** argv) {
    if (argc == 2 && std::string_view{argv[1]} == "--version") {
        std::cout << "PAQ6-Next " << paq6next::version() << '\n';
        return 0;
    }
    const bool compress_command =
        (argc == 4 || (argc == 6 && std::string_view{argv[4]} == "--codec")) &&
        std::string_view{argv[1]} == "c";
    const std::string_view codec_name = argc == 6 ? std::string_view{argv[5]} : "paq";
    if (compress_command && codec_name != "paq" && codec_name != "lzma2") {
        std::cerr << "Unsupported codec. Choose paq or lzma2.\\n";
        return 2;
    }
    const bool decompress_command =
        (argc == 4 || argc == 5) && std::string_view{argv[1]} == "d";
    if (compress_command || decompress_command) {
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
            if (compress_command && codec_name == "lzma2") {
                const auto bytes = read_file_bounded(input_path);
                const auto packed = paq6next::Archive::compress(bytes, paq6next::ArchiveCodec::Lzma2);
                std::ofstream archive(temporary_path, std::ios::binary | std::ios::trunc);
                if (!archive) throw std::runtime_error("Cannot create temporary archive");
                archive.write(reinterpret_cast<const char*>(packed.data()),
                              static_cast<std::streamsize>(packed.size()));
                archive.close();
                if (!archive) throw std::runtime_error("Failed to write LZMA2 archive");
                publish_temporary_file(temporary_path, output_path);
                std::cout << "LZMA2-compressed " << bytes.size() << " bytes into "
                          << std::filesystem::file_size(output_path) << " bytes.\\n";
            } else if (compress_command) {
                std::ifstream input(input_path, std::ios::binary);
                if (!input) throw std::runtime_error("Cannot open input file");
                const auto original_size = std::filesystem::file_size(input_path);
                std::fstream archive(temporary_path, std::ios::binary | std::ios::in |
                                                       std::ios::out | std::ios::trunc);
                if (!archive) throw std::runtime_error("Cannot create temporary archive");
                paq6next::Archive::compress(input, archive, [&](std::uint64_t done, std::uint64_t) {
                    std::cerr << "P6PROGRESS " << done << ' ' << original_size << '\n' << std::flush;
                });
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
                std::uint64_t max_output_size = 1ull << 30u;
                if (argc == 5) {
                    const std::string_view limit_text{argv[4]};
                    const auto parsed = std::from_chars(limit_text.data(),
                        limit_text.data() + limit_text.size(), max_output_size);
                    if (parsed.ec != std::errc{} ||
                        parsed.ptr != limit_text.data() + limit_text.size())
                        throw std::runtime_error("Invalid maximum output size");
                }
                paq6next::Archive::decompress(archive, output, max_output_size,
                    [&](std::uint64_t done, std::uint64_t total) {
                        std::cerr << "P6PROGRESS " << done << ' ' << total << '\n' << std::flush;
                    });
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
