#include "paq6next/adaptive_predictor_router.hpp"
#include "paq6next/numeric_field_model.hpp"
#include "paq6next/utf8_structure_model.hpp"

#include <array>
#include <cstdint>
#include <string_view>

int main() {
    paq6next::NumericFieldModel numeric_a, numeric_b;
    constexpr std::string_view values = "1234567890,123.45;-98765";
    for (unsigned pass = 0; pass < 40u; ++pass)
        for (const unsigned char c : values)
            for (int bit = 7; bit >= 0; --bit) {
                const bool value = ((c >> bit) & 1u) != 0u;
                numeric_a.update(value);
                numeric_b.update(value);
            }
    if (numeric_a.probability_zero(0u) != numeric_b.probability_zero(0u)) return 1;

    paq6next::Utf8StructureModel utf8_a, utf8_b;
    constexpr std::array<std::uint8_t, 6> utf8_bytes{0xD9u, 0x85u, 0xD8u, 0xB1u, 0xD8u, 0xADu};
    for (unsigned pass = 0; pass < 40u; ++pass)
        for (const auto c : utf8_bytes)
            for (int bit = 7; bit >= 0; --bit) {
                const bool value = ((c >> bit) & 1u) != 0u;
                utf8_a.update(value);
                utf8_b.update(value);
            }
    if (utf8_a.probability_zero(0u) != utf8_b.probability_zero(0u)) return 2;

    using Router = paq6next::AdaptivePredictorRouter<3u, 6u>;
    Router router;
    Router::Predictions predictions{1000u, 32000u, 64000u};
    const auto initial = router.route(predictions, 1u, 2u);
    for (unsigned i = 0; i < 2048u; ++i)
        router.update(predictions, true, 1u, 2u);
    const auto trained = router.route(predictions, 1u, 2u);
    if (trained[0] >= initial[0]) return 3;
    if (router.reliability()[1][2][0] <= router.reliability()[1][2][2]) return 4;
    if (router.reliability()[0][2][0] != 0u) return 5; // regime isolation

    // Proper-score check: a calibrated neutral predictor must not outrank a
    // specialist that repeatedly predicts the observed outcome confidently.
    Router scoring;
    for (unsigned i = 0; i < 4096u; ++i) {
        const bool bit = (i & 1u) != 0u;
        Router::Predictions sample{
            32768u,
            static_cast<std::uint16_t>(bit ? 1000u : 64535u),
            static_cast<std::uint16_t>(bit ? 64535u : 1000u)
        };
        scoring.update(sample, bit, 3u, 4u);
    }
    if (scoring.reliability()[3][4][1] <= scoring.reliability()[3][4][0]) return 6;
    if (scoring.reliability()[3][4][2] >= scoring.reliability()[3][4][1]) return 7;

    Router drift;
    Router::Predictions confident{1000u, 32000u, 64000u};
    for (unsigned i = 0; i < 2048u; ++i)
        drift.update(confident, true, 5u, 5u);
    const auto before_shift = drift.reliability()[5][5][0];
    for (unsigned i = 0; i < 48u; ++i)
        drift.update(confident, false, 5u, 5u);
    if (drift.reliability()[5][5][0] >= before_shift / 2u) return 8;
    return 0;
}
