#pragma once

#include "paq6next/bit_position_mixer.hpp"
#include "paq6next/data_type_model.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace paq6next {

// Five independently trained bit-position ensembles. Only the currently detected
// data regime is updated, allowing text/numeric/structured/binary regions to learn
// different predictor weights without resetting the shared predictors.
template <std::size_t N>
class DataRegimeMixer final {
public:
    [[nodiscard]] std::uint16_t mix(
        const std::array<std::uint16_t, N>& predictions,
        unsigned regime, unsigned bit_index) const noexcept {
        return mixers_[regime % mixers_.size()].mix(predictions, bit_index);
    }

    void update(const std::array<std::uint16_t, N>& predictions, bool bit,
                std::uint16_t predicted, unsigned regime,
                unsigned bit_index) noexcept {
        mixers_[regime % mixers_.size()].update(
            predictions, bit, predicted, bit_index);
    }

private:
    std::array<BitPositionMixer<N>, DataTypeModel::RegimeCount> mixers_{};
};

} // namespace paq6next
