#include "paq6next/archive.hpp"

#include <chrono>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using Bytes = std::vector<std::uint8_t>;

void report(const std::string& name, const Bytes& data) {
    const auto start = std::chrono::steady_clock::now();
    const auto packed = paq6next::Archive::compress(data);
    const auto middle = std::chrono::steady_clock::now();
    const auto restored = paq6next::Archive::decompress(packed);
    const auto end = std::chrono::steady_clock::now();
    if (restored != data) throw std::runtime_error("benchmark round-trip failed: " + name);

    const auto encode_ms = std::chrono::duration<double, std::milli>(middle - start).count();
    const auto decode_ms = std::chrono::duration<double, std::milli>(end - middle).count();
    const double ratio = data.empty() ? 0.0 :
        100.0 * static_cast<double>(packed.size()) / static_cast<double>(data.size());
    std::cout << std::left << std::setw(20) << name
              << std::right << std::setw(12) << data.size()
              << std::setw(14) << packed.size()
              << std::setw(11) << std::fixed << std::setprecision(2) << ratio << "%"
              << std::setw(13) << std::setprecision(1) << encode_ms
              << std::setw(13) << decode_ms << '\n';
}
}

int main() {
    constexpr std::size_t Size = 32768u;
    Bytes repeated(Size, static_cast<std::uint8_t>('A'));
    Bytes text;
    const std::string paragraph =
        "PAQ6-Next is an experimental predictive compressor. "
        "Repeated patterns and structured text are useful test inputs.\n";
    while (text.size() < Size)
        text.insert(text.end(), paragraph.begin(), paragraph.end());
    text.resize(Size);

    Bytes csv;
    const std::string row = "2026-12-25,Truck-07,Customer-014,125.50,Delivered,\n";
    while (csv.size() < Size) csv.insert(csv.end(), row.begin(), row.end());
    csv.resize(Size);

    Bytes random(Size);
    std::mt19937 generator(0x50364E58u);
    for (auto& byte : random) byte = static_cast<std::uint8_t>(generator() & 0xFFu);

    Bytes json;
    const std::string object =
        "{\"date\":\"2026-12-25\",\"vehicle\":\"truck-07\","
        "\"quantity\":125.5,\"status\":\"delivered\"}\n";
    while (json.size() < Size) json.insert(json.end(), object.begin(), object.end());
    json.resize(Size);

    std::cout << "P6NX v11 benchmark (synthetic, deterministic; not a ZIP/7z comparison)\n"
              << std::left << std::setw(20) << "Dataset"
              << std::right << std::setw(12) << "Input"
              << std::setw(14) << "Archive"
              << std::setw(11) << "Size"
              << std::setw(13) << "Encode ms"
              << std::setw(13) << "Decode ms" << '\n';
    report("repeated-byte", repeated);
    report("plain-text", text);
    report("CSV-like", csv);
    report("JSON-like", json);
    report("random-bytes", random);
}
