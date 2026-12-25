#include "paq6next/data_type_model.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <string_view>

int main() {
    paq6next::DataTypeModel text_model;
    constexpr std::string_view text = "the quick brown fox jumps over the lazy dog\n";
    for (unsigned pass = 0; pass < 20u; ++pass)
        for (const unsigned char c : text)
            for (int bit = 7; bit >= 0; --bit)
                text_model.update(((c >> bit) & 1u) != 0u);
    if (text_model.regime() != 1u && text_model.regime() != 3u) {
        std::cerr << "Text profile was not classified as text/structured text.\n";
        return 1;
    }

    paq6next::DataTypeModel numeric_model;
    constexpr std::string_view numeric = "1234567890,12345;98765\n";
    for (unsigned pass = 0; pass < 20u; ++pass)
        for (const unsigned char c : numeric)
            for (int bit = 7; bit >= 0; --bit)
                numeric_model.update(((c >> bit) & 1u) != 0u);
    if (numeric_model.regime() != 2u && numeric_model.regime() != 3u) {
        std::cerr << "Numeric profile was not classified as numeric/structured.\n";
        return 1;
    }

    paq6next::DataTypeModel binary_model;
    for (unsigned pass = 0; pass < 20u; ++pass)
        for (unsigned value = 0; value < 32u; ++value)
            for (int bit = 7; bit >= 0; --bit)
                binary_model.update(((value >> bit) & 1u) != 0u);
    if (binary_model.regime() != 0u) {
        std::cerr << "Binary profile was not classified as binary/general.\n";
        return 1;
    }
    paq6next::DataTypeModel structured_model;
    constexpr std::string_view structured = "{\"key\":123,\"value\":[1,2,3]}\n";
    for (unsigned pass = 0; pass < 20u; ++pass)
        for (const unsigned char c : structured)
            for (int bit = 7; bit >= 0; --bit)
                structured_model.update(((c >> bit) & 1u) != 0u);
    if (structured_model.regime() != 3u) {
        std::cerr << "Structured-text profile was not classified correctly.\n";
        return 1;
    }

    paq6next::DataTypeModel high_byte_model;
    const std::array<std::uint8_t, 2> high_bytes{0xD0u, 0xB0u};
    for (unsigned pass = 0; pass < 20u; ++pass)
        for (const auto value : high_bytes)
            for (int bit = 7; bit >= 0; --bit)
                high_byte_model.update(((value >> bit) & 1u) != 0u);
    if (high_byte_model.regime() != 4u) {
        std::cerr << "High-byte profile was not classified correctly.\n";
        return 1;
    }
    paq6next::DataTypeModel entropy_model;
    for (unsigned pass = 0; pass < 20u; ++pass)
        for (unsigned value = 0; value < 256u; ++value)
            for (int bit = 7; bit >= 0; --bit)
                entropy_model.update(((value >> bit) & 1u) != 0u);
    if (entropy_model.regime() != 5u) {
        std::cerr << "High-entropy profile was not classified as likely precompressed.\\n";
        return 1;
    }
    return 0;
}
