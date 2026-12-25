#include "paq6next/multi_candidate_match_model.hpp"
#include <cstdint>
#include <iostream>
#include <string_view>
int main() {
    paq6next::MultiCandidateMatchModel model;
    constexpr std::string_view data = "ABCD-one-ABCD-two-ABCD-one-ABCD-two-ABCD-one-";
    for (unsigned pass=0; pass<10u; ++pass)
        for (unsigned char c : data)
            for (int bit=7; bit>=0; --bit) model.update(((c >> bit)&1u)!=0u);
    constexpr std::string_view prefix = "ABCD-";
    for (unsigned char c : prefix)
        for (int bit=7; bit>=0; --bit) model.update(((c >> bit)&1u)!=0u);
    if (model.probability_zero(0u) == 32768u) {
        std::cerr << "Multi-candidate match model remained neutral.\n";
        return 1;
    }
    return 0;
}
