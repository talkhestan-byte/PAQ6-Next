#include "paq6next/match_continuation_model.hpp"
#include <cstdint>
#include <iostream>
#include <string_view>
int main() {
    paq6next::MatchContinuationModel model;
    constexpr std::string_view sample = "abc123xyzabc123xyzabc123xyz";
    for (unsigned pass=0; pass<8u; ++pass)
        for (unsigned char c : sample)
            for (int bit=7; bit>=0; --bit) model.update(((c >> bit)&1u)!=0u);
    // After the repeated prefix, the learned copy candidate should be non-neutral.
    constexpr std::string_view prefix = "abc123xyzabc123";
    for (unsigned char c : prefix)
        for (int bit=7; bit>=0; --bit) model.update(((c >> bit)&1u)!=0u);
    if (model.probability_zero(0u) == 32768u) {
        std::cerr << "Match continuation model did not activate.\n";
        return 1;
    }
    return 0;
}
