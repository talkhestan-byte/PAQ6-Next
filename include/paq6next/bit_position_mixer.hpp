#pragma once
#include "paq6next/logistic_gradient_mixer.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
namespace paq6next {
template<std::size_t N> class BitPositionMixer final {
public:
 BitPositionMixer()
  : mixers_{LogisticGradientMixer<N>(4u),LogisticGradientMixer<N>(4u),
            LogisticGradientMixer<N>(4u),LogisticGradientMixer<N>(4u),
            LogisticGradientMixer<N>(4u),LogisticGradientMixer<N>(4u),
            LogisticGradientMixer<N>(4u),LogisticGradientMixer<N>(4u)} {}
 std::uint16_t mix(const std::array<std::uint16_t,N>& p,unsigned bit) const noexcept { return mixers_[bit&7u].mix(p); }
 void update(const std::array<std::uint16_t,N>& p,bool value,std::uint16_t predicted,unsigned bit) noexcept { mixers_[bit&7u].update(p,value,predicted); }
private: std::array<LogisticGradientMixer<N>,8u> mixers_;
};
}
