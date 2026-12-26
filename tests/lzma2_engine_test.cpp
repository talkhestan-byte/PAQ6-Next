#include "paq6next/lzma2_engine.hpp"
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <vector>
int main() {
 try {
  std::vector<std::uint8_t> src(256u*1024u);
  for (std::size_t i=0;i<src.size();++i) src[i]=static_cast<std::uint8_t>((i/97u)%13u);
  const auto packed=paq6next::lzma2::encode(src,5,1u<<20);
  const auto restored=paq6next::lzma2::decode(packed.properties,packed.bytes,src.size(),src.size());
  if(restored!=src) throw std::runtime_error("round trip mismatch");
  auto truncated=packed.bytes; truncated.pop_back(); bool rejected=false;
  try { (void)paq6next::lzma2::decode(packed.properties,truncated,src.size(),src.size()); }
  catch(...) { rejected=true; }
  if(!rejected) throw std::runtime_error("truncated stream accepted");
  bool capped=false;
  try { (void)paq6next::lzma2::decode(packed.properties,packed.bytes,src.size(),src.size()-1); }
  catch(const std::length_error&) { capped=true; }
  if(!capped) throw std::runtime_error("output limit ignored");
  std::cout<<"LZMA2 SDK round-trip passed; payload="<<packed.bytes.size()<<" bytes\\n";
  return 0;
 } catch(const std::exception& e) { std::cerr<<e.what()<<'\\n'; return 1; }
}
