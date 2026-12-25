#include "paq6next/text_structure_model.hpp"
#include <cstdint>
#include <iostream>
#include <string_view>
int main() {
    paq6next::TextStructureModel model;
    constexpr std::string_view sample = "Truck 125 delivered\nTruck 125 delivered\n";
    for (unsigned pass=0; pass<10u; ++pass)
        for (unsigned char c : sample)
            for (int bit=7; bit>=0; --bit) model.update(((c >> bit)&1u)!=0u);
    constexpr std::string_view prefix = "Truck ";
    for (unsigned char c : prefix)
        for (int bit=7; bit>=0; --bit) model.update(((c >> bit)&1u)!=0u);
    if (model.probability_zero(0u) == 32768u) {
        std::cerr << "Text structure model did not learn repeated token structure.\n";
        return 1;
    }
    return 0;
}
