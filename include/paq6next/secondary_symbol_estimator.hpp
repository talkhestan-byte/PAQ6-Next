#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
namespace paq6next {
// Context-conditioned piecewise-linear secondary probability estimator.
class SecondarySymbolEstimator final {
public:
 static constexpr std::size_t BinCount=64u, ContextCount=8u;
 explicit SecondarySymbolEstimator(std::uint8_t shift=7u): shift_(shift) {
  if(shift_==0u || shift_>15u) throw std::invalid_argument("SSE shift must be in [1,15]");
  for(auto& c: bins_) for(auto& p:c) p=32768u;
 }
 [[nodiscard]] std::uint16_t estimate(std::uint16_t p,std::size_t c) const {
  if(c>=ContextCount) throw std::out_of_range("SSE context");
  const std::uint32_t x=static_cast<std::uint32_t>(p)*(BinCount-1u);
  const std::size_t lo=x/65535u;
  const std::uint32_t f=x%65535u;
  const std::size_t hi=lo+(lo+1u<BinCount?1u:0u);
  const std::uint64_t v=static_cast<std::uint64_t>(bins_[c][lo])*(65535u-f)+
                        static_cast<std::uint64_t>(bins_[c][hi])*f;
  const auto q=static_cast<std::uint32_t>((v+32767u)/65535u);
  return static_cast<std::uint16_t>(q==0u?1u:q);
 }
 void update(std::uint16_t p,std::size_t c,bool bit) {
  if(c>=ContextCount) throw std::out_of_range("SSE context");
  const std::uint32_t x=static_cast<std::uint32_t>(p)*(BinCount-1u);
  const std::size_t lo=x/65535u, hi=lo+(lo+1u<BinCount?1u:0u);
  update_one(bins_[c][lo],bit);
  if(hi!=lo) update_one(bins_[c][hi],bit);
 }
private:
 void update_one(std::uint16_t& p,bool bit) const noexcept {
  if(!bit) p=static_cast<std::uint16_t>(p+((65535u-p)>>shift_));
  else p=static_cast<std::uint16_t>(p-(p>>shift_));
  if(p==0u) p=1u;
 }
 std::array<std::array<std::uint16_t,BinCount>,ContextCount> bins_{};
 std::uint8_t shift_;
};
} // namespace paq6next
