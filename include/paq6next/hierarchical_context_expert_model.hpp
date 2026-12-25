#pragma once
#include "paq6next/adaptive_predictor_router.hpp"
#include "paq6next/compact_adaptive_bit_model.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>
namespace paq6next {
// Experimental bounded experts for 1, 2, 4 and 8 previous bytes.
// Not wired into archive v12: benchmark before assigning a new format version.
class HierarchicalContextExpertModel final {
public:
 static constexpr std::size_t ExpertCount=4u, ContextCount=1u<<12u;
 HierarchicalContextExpertModel():models_(ExpertCount*ContextCount*8u){refresh_keys();}
 [[nodiscard]] std::uint16_t probability_zero(unsigned bit_index) const noexcept {
  const auto bp=bit_index&7u; std::array<std::uint16_t,ExpertCount> raw{};
  for(std::size_t e=0;e<ExpertCount;++e) raw[e]=models_[index(e,keys_[e],bp)].probability_zero();
  const auto routed=router_.route(raw,0u,bp); std::uint32_t sum=0u;
  for(auto p:routed) sum+=p;
  const auto mixed=(sum+ExpertCount/2u)/ExpertCount;
  return static_cast<std::uint16_t>(mixed<1u?1u:(mixed>65535u?65535u:mixed));
 }
 void update(bool bit,unsigned bit_index) noexcept {
  const auto bp=bit_index&7u; std::array<std::uint16_t,ExpertCount> raw{};
  for(std::size_t e=0;e<ExpertCount;++e) raw[e]=models_[index(e,keys_[e],bp)].probability_zero();
  router_.update(raw,bit,0u,bp);
  for(std::size_t e=0;e<ExpertCount;++e) models_[index(e,keys_[e],bp)].update(bit);
  current_byte_=static_cast<std::uint8_t>((current_byte_<<1u)|(bit?1u:0u));
  if(++bits_in_byte_==8u){for(std::size_t i=7u;i>0u;--i)history_[i]=history_[i-1u];
   history_[0]=current_byte_;current_byte_=0u;bits_in_byte_=0u;refresh_keys();}
 }
 [[nodiscard]] const auto& reliability() const noexcept{return router_.reliability();}
private:
 static std::size_t index(std::size_t e,std::uint16_t key,unsigned bp) noexcept{return(e*ContextCount+key)*8u+bp;}
 static std::uint16_t hash_suffix(const std::array<std::uint8_t,8>& h,std::size_t n) noexcept{
  std::uint32_t x=2166136261u;for(std::size_t i=0;i<n;++i){x^=h[i];x*=16777619u;}x^=x>>16u;return static_cast<std::uint16_t>(x&(ContextCount-1u));
 }
 void refresh_keys() noexcept{constexpr std::array<std::size_t,4> lengths{1u,2u,4u,8u};for(std::size_t i=0;i<4u;++i)keys_[i]=hash_suffix(history_,lengths[i]);}
 std::vector<CompactAdaptiveBitModel> models_;
 AdaptivePredictorRouter<ExpertCount,1u> router_;
 std::array<std::uint8_t,8> history_{};std::array<std::uint16_t,ExpertCount> keys_{};
 std::uint8_t current_byte_{0u};unsigned bits_in_byte_{0u};
};
}
