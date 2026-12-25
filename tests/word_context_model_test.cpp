#include "paq6next/word_context_model.hpp"

#include <cstdint>
#include <iostream>
#include <string_view>

int main() {
    paq6next::WordContextModel model;
    for (unsigned bit = 0; bit < 8u; ++bit) {
        if (model.probability_zero(bit) != 32768u) {
            std::cerr << "Untrained word-context model must be neutral.\\n";
            return 1;
        }
    }

    constexpr std::string_view sample = "truck-07 delivered 125.50\\n";
    for (unsigned pass = 0; pass < 8u; ++pass) {
        for (const unsigned char byte : sample) {
            for (int bit = 7; bit >= 0; --bit)
                model.update(((byte >> bit) & 1u) != 0u);
        }
    }

    // Repeat the same token prefix. The model should become non-neutral once
    // it has observed the surrounding word sequence several times.
    for (const unsigned char byte : sample) {
        for (int bit = 7; bit >= 0; --bit)
            model.update(((byte >> bit) & 1u) != 0u);
    }
    bool adapted = false;
    for (unsigned bit = 0; bit < 8u; ++bit)
        adapted = adapted || model.probability_zero(bit) != 32768u;
    if (!adapted) {
        std::cerr << "Word-context model did not adapt to repeated text.\\n";
        return 1;
    }
    return 0;
}
