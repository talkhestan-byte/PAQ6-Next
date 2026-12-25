#include "paq6next/version.hpp"
#include <cassert>
int main() {
    assert(!paq6next::version().empty());
    return 0;
}
