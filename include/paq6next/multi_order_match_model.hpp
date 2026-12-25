#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
namespace paq6next {
class MultiOrderMatchModel final {
public:
 std::uint16_t probability_zero(unsigned bit_index) const noexcept {
  const auto& a=short_table_[short_key_]; const auto& b=long_table_[long_key_];
  std::int32_t vote=0; std::uint32_t strength=0;
  accumulate(a,bit_index,2u,vote,strength); accumulate(b,bit_index,3u,vote,strength);
  if(!strength) return 32768u;
  const auto raw=static_cast<std::uint32_t>(vote<0?-vote:vote)*12000u/strength;
  const auto mag=static_cast<std::int32_t>(raw>12000u?12000u:raw);
  return static_cast<std::uint16_t>(vote>=0?32768+mag:32768-mag);
 }
 void update(bool bit) noexcept {
  current_=static_cast<std::uint8_t>((current_<<1u)|(bit?1u:0u));
  if(++bits_!=8u) return;
  learn(short_table_[short_key_],current_); learn(long_table_[long_key_],current_);
  for(std::size_t i=0;i+1u<history_.size();++i) history_[i]=history_[i+1u];
  history_.back()=current_; current_=0u; bits_=0u;
  short_key_=hash(3u); long_key_=hash(6u);
 }
private:
 struct Entry { std::uint8_t value{0u}; std::uint8_t confidence{0u}; };
 static void learn(Entry& e,std::uint8_t v) noexcept {
  if(!e.confidence||e.value!=v){e.value=v;e.confidence=1u;} else if(e.confidence<15u) ++e.confidence;
 }
 static void accumulate(const Entry& e,unsigned bit,std::uint32_t weight,std::int32_t& vote,std::uint32_t& strength) noexcept {
  if(!e.confidence) return; const auto c=static_cast<std::uint32_t>(e.confidence)*weight;
  const bool zero=((e.value>>(7u-bit))&1u)==0u;
  vote+=zero?static_cast<std::int32_t>(c):-static_cast<std::int32_t>(c); strength+=c;
 }
 std::size_t hash(std::size_t count) const noexcept {
  std::uint32_t h=2166136261u; const auto begin=history_.size()-count;
  for(std::size_t i=begin;i<history_.size();++i){h^=history_[i];h*=16777619u;}
  h^=h>>16u; return static_cast<std::size_t>(h&0xFFFFu);
 }
 std::array<Entry,65536u> short_table_{},long_table_{};
 std::array<std::uint8_t,6u> history_{};
 std::size_t short_key_{0u},long_key_{0u};
 std::uint8_t current_{0u}; unsigned bits_{0u};
};
}
