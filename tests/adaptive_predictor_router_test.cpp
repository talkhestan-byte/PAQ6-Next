#include "paq6next/adaptive_predictor_router.hpp"
#include "paq6next/numeric_field_model.hpp"
#include "paq6next/utf8_structure_model.hpp"

#include <array>
#include <cstdint>
#include <string_view>

int main() {
    paq6next::NumericFieldModel numeric;
    constexpr std::string_view values = "1234567890,123.45;-98765";
    for (unsigned pass = 0; pass < 40u; ++pass)
        for (const unsigned char c : values)
            for (int bit = 7; bit >= 0; --bit)
                numeric.update(((c >> bit) & 1u) != 0u);
    const auto numeric_prediction = numeric.probability_zero(0u);
    if (numeric_prediction == 32768u) return 1;

    paq6next::Utf8StructureModel utf8;
    constexpr std::array<std::uint8_t, 6> utf8_bytes{0xD9u, 0x85u, 0xD8u, 0xB1u, 0xD8u, 0xADu};
    for (unsigned pass = 0; pass < 40u; ++pass)
        for (const auto c : utf8_bytes)
            for (int bit = 7; bit >= 0; --bit)
                utf8.update(((c >> bit) & 1u) != 0u);
    if (utf8.probability_zero(0u) == 32768u) return 2;

    using Router = paq6next::AdaptivePredictorRouter<3u, 6u>;
    Router router;
    Router::Predictions predictions{1000u, 32000u, 64000u};
    const auto initial = router.route(predictions, 1u, 2u);
    for (unsigned i = 0; i < 2048u; ++i)
        router.update(predictions, false, 1u, 2u);
    const auto trained = router.route(predictions, 1u, 2u);
    if (trained[0] >= initial[0]) return 3;
    if (trained[2] >= initial[2]) return 4;
    if (router.reliability()[1][2][0] <= router.reliability()[1][2][2]) return 5;
    return 0;
}
