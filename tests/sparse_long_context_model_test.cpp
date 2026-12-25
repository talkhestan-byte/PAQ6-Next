#include "paq6next/sparse_long_context_model.hpp"
#include <cstdint>
#include <iostream>
#include <string_view>
int main() {
    paq6next::SparseLongContextModel model;
    constexpr std::string_view text = "invoice=1250;truck=42;customer=alpha\n";
    for (unsigned pass=0; pass<12u; ++pass)
        for (unsigned char c : text)
            for (int bit=7; bit>=0; --bit) model.update(((c >> bit)&1u)!=0u);
    if (model.probability_zero(0u) == 32768u) {
        std::cerr << "Sparse long-context model remained neutral.\n";
        return 1;
    }
    return 0;
}
