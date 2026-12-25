#include "paq6next/arithmetic_coder.hpp"
#include "paq6next/hierarchical_context_expert_model.hpp"
#include "paq6next/adaptive_bit_model.hpp"
#include "paq6next/compact_adaptive_bit_model.hpp"
#include "paq6next/byte_context_model.hpp"
#include "paq6next/second_order_byte_context_model.hpp"
#include "paq6next/run_length_model.hpp"
#include "paq6next/long_range_match_model.hpp"
#include "paq6next/fourth_order_byte_context_model.hpp"
#include "paq6next/word_context_model.hpp"
#include "paq6next/byte_delta_model.hpp"
#include "paq6next/text_structure_model.hpp"
#include "paq6next/match_continuation_model.hpp"
#include "paq6next/sparse_long_context_model.hpp"
#include "paq6next/multi_candidate_match_model.hpp"
#include "paq6next/data_type_model.hpp"
#include "paq6next/numeric_field_model.hpp"
#include "paq6next/utf8_structure_model.hpp"
#include "paq6next/adaptive_predictor_router.hpp"
#include "paq6next/data_regime_mixer.hpp"
#include "paq6next/secondary_symbol_estimator.hpp"
#include <array>
#include <chrono>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>
namespace {
using namespace paq6next;
using Bytes=std::vector<std::uint8_t>;
// Exact v12 predictor ensemble and update order, lifted from archive.cpp so
// the experiment compares predictors through the same arithmetic coder.
class V12Ensemble {
public:
 std::uint16_t probability_zero(unsigned bp) const {
  const auto regime=data_.regime();
  const std::array<std::uint16_t,15> p{global_.probability_zero(),context_.probability_zero(),second_.probability_zero(),run_.probability_zero(),long_match_.probability_zero(bp),fourth_.probability_zero(bp),word_.probability_zero(bp),delta_.probability_zero(bp),text_.probability_zero(bp),continuation_.probability_zero(bp),sparse_.probability_zero(bp),multi_.probability_zero(bp),data_.probability_zero(bp),numeric_.probability_zero(bp),utf8_.probability_zero(bp)};
  const auto mixed=mixer_.mix(router_.route(p,regime,bp),regime,bp);
   return sse_.estimate(mixed,bp);
 }
 void update(bool bit,unsigned bp) {
  const auto regime=data_.regime();
  const std::array<std::uint16_t,15> p{global_.probability_zero(),context_.probability_zero(),second_.probability_zero(),run_.probability_zero(),long_match_.probability_zero(bp),fourth_.probability_zero(bp),word_.probability_zero(bp),delta_.probability_zero(bp),text_.probability_zero(bp),continuation_.probability_zero(bp),sparse_.probability_zero(bp),multi_.probability_zero(bp),data_.probability_zero(bp),numeric_.probability_zero(bp),utf8_.probability_zero(bp)};
  const auto routed=router_.route(p,regime,bp);const auto mixed=mixer_.mix(routed,regime,bp);
  sse_.update(mixed,bp,bit);mixer_.update(routed,bit,mixed,regime,bp);router_.update(p,bit,regime,bp);
  global_.update(bit);context_.update(bit);second_.update(bit);run_.update(bit);long_match_.update(bit);fourth_.update(bit);word_.update(bit);delta_.update(bit);text_.update(bit);continuation_.update(bit);sparse_.update(bit);multi_.update(bit);data_.update(bit);numeric_.update(bit);utf8_.update(bit);
 }
private:
 AdaptiveBitModel global_;ByteContextModel context_;SecondOrderByteContextModel second_;RunLengthModel run_;LongRangeMatchModel long_match_;FourthOrderByteContextModel fourth_;WordContextModel word_;ByteDeltaModel delta_;TextStructureModel text_;MatchContinuationModel continuation_;SparseLongContextModel sparse_;MultiCandidateMatchModel multi_;DataTypeModel data_;NumericFieldModel numeric_;Utf8StructureModel utf8_;AdaptivePredictorRouter<15,DataTypeModel::RegimeCount> router_;DataRegimeMixer<15> mixer_;SecondarySymbolEstimator sse_;
};
template<class Model> struct Result{std::size_t packed{};double encode_ms{},decode_ms{};bool roundtrip{};};
template<class Model> Result<Model> measure(const Bytes& data){
 Model em;paq6next::ArithmeticEncoder enc;auto t0=std::chrono::steady_clock::now();
 for(auto b:data)for(unsigned bp=0;bp<8u;++bp){bool bit=((b>>(7u-bp))&1u)!=0u;enc.encode_bit(bit,em.probability_zero(bp));em.update(bit,bp);}
 auto packed=enc.finish();auto t1=std::chrono::steady_clock::now();Model dm;paq6next::ArithmeticDecoder dec{packed};Bytes restored(data.size());
 for(auto& b:restored)for(unsigned bp=0;bp<8u;++bp){bool bit=dec.decode_bit(dm.probability_zero(bp));dm.update(bit,bp);b=static_cast<std::uint8_t>((b<<1u)|(bit?1u:0u));}
 auto t2=std::chrono::steady_clock::now();return{packed.size(),std::chrono::duration<double,std::milli>(t1-t0).count(),std::chrono::duration<double,std::milli>(t2-t1).count(),restored==data};
}
void report(const std::string& name,const Bytes& data){
 const auto base=measure<V12Ensemble>(data);\n  const auto hier=measure<paq6next::HierarchicalContextExpertModel>(data);
 if(!base.roundtrip||!hier.roundtrip)throw std::runtime_error("round-trip failure: "+name);
 const auto gain=100.0*(static_cast<double>(base.packed)-static_cast<double>(hier.packed))/static_cast<double>(base.packed);
 std::cout<<std::left<<std::setw(18)<<name<<std::right<<std::setw(10)<<data.size()<<std::setw(12)<<base.packed<<std::setw(12)<<hier.packed<<std::setw(10)<<std::fixed<<std::setprecision(2)<<gain<<"%"<<std::setw(12)<<std::setprecision(1)<<base.encode_ms<<std::setw(12)<<hier.encode_ms<<std::setw(12)<<base.decode_ms<<std::setw(12)<<hier.decode_ms<<"\n";
}
}
int main(){
 constexpr std::size_t N=256u*1024u;Bytes text,csv,json,repeat(N,'A'),numeric,random(N);
 const std::string t="PAQ6-Next is an experimental predictive compressor. Repeated patterns in structured text provide useful contexts.\n";
 const std::string c="2026-12-25,Truck-07,Customer-014,125.50,Delivered,North Yard\n";
 const std::string j="{\"date\":\"2026-12-25\",\"vehicle\":\"truck-07\",\"quantity\":125.5,\"status\":\"delivered\"}\n";
 const std::string n="000001,125.500,0.03125,65535,20261225,1\n";
 auto fill=[=](Bytes& out,const std::string& pat){while(out.size()<N)out.insert(out.end(),pat.begin(),pat.end());out.resize(N);};
 fill(text,t);fill(csv,c);fill(json,j);fill(numeric,n);std::mt19937 rng(0x50364E58u);for(auto& b:random)b=static_cast<std::uint8_t>(rng());
 std::cout<<"Exact v12 15-expert ensemble vs standalone hierarchical 4-expert candidate; synthetic deterministic inputs.\n"
 <<"Positive gain means hierarchical candidate produced fewer arithmetic payload bytes. Model state memory is reported separately.\n"
 <<std::left<<std::setw(18)<<"Dataset"<<std::right<<std::setw(10)<<"Input"<<std::setw(12)<<"v12 bytes"<<std::setw(12)<<"Hier bytes"<<std::setw(10)<<"Gain"<<std::setw(12)<<"v12 enc"<<std::setw(12)<<"Hier enc"<<std::setw(12)<<"v12 dec"<<std::setw(12)<<"Hier dec"<<"\n";
 report("repeated-byte",repeat);report("plain-text",text);report("CSV-like",csv);report("JSON-like",json);report("numeric",numeric);report("random",random);
 constexpr std::size_t hier_states=paq6next::HierarchicalContextExpertModel::ExpertCount*paq6next::HierarchicalContextExpertModel::ContextCount*8u;
 std::cout<<"Hierarchical bit-model cells: "<<hier_states<<"; approximate state bytes: "<<hier_states*sizeof(paq6next::CompactAdaptiveBitModel)<<" (excludes vector/allocation overhead).\n";
}
