#include "paq6next/version.hpp"
#include <iostream>
#include <string_view>
int main(int argc, char** argv) {
    if (argc == 2 && std::string_view{argv[1]} == "--version") {
        std::cout << "PAQ6-Next " << paq6next::version() << '\n';
        return 0;
    }
    std::cout << "PAQ6-Next " << paq6next::version() << '\n'
              << "Compression engine is under development.\n"
              << "Usage: paq6next --version\n";
    return 0;
}
