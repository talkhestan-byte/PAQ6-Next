#include "paq6next/arithmetic_coder.hpp"
#include "paq6next/byte_context_model.hpp"
#include "paq6next/hierarchical_context_expert_model.hpp"
#include <chrono>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>
namespace {
using Bytes=std::vector<std::uint8_t>;
template<class Model> std::uint16_t predict(const Model& model,unsigned bp){
 if constexpr(requires{model.probability_zero(bp);}) return model.probability_zero(bp);
 else return model.probability_zero();
}
template<class Model> void learn(Model& model,bool bit,unsigned bp){
 if constexpr(requires{model.update(bit,bp);}) model.update(bit,bp);
 else model.update(bit);
}
template<class Model> struct Result{std::size_t packed{};double encode_ms{},decode_ms{};bool roundtrip{};};
template<class Model> Result<Model> measure(const Bytes& data){
 Model encoder_model;paq6next::ArithmeticEncoder encoder;
 const auto e0=std::chrono::steady_clock::now();
 for(auto byte:data)for(unsigned bp=0;bp<8u;++bp){const bool bit=((byte>>(7u-bp))&1u)!=0u;encoder.encode_bit(bit,predict(encoder_model,bp));learn(encoder_model,bit,bp);}
 auto packed=encoder.finish();const auto e1=std::chrono::steady_clock::now();
 Model decoder_model;paq6next::ArithmeticDecoder decoder{packed};Bytes restored(data.size());
 for(auto& byte:restored)for(unsigned bp=0;bp<8u;++bp){const bool bit=decoder.decode_bit(predict(decoder_model,bp));learn(decoder_model,bit,bp);byte=static_cast<std::uint8_t>((byte<<1u)|(bit?1u:0u));}
 const auto e2=std::chrono::steady_clock::now();
 return {packed.size(),std::chrono::duration<double,std::milli>(e1-e0).count(),std::chrono::duration<double,std::milli>(e2-e1).count(),restored==data};
}
void report(const std::string& name,const Bytes& data){
 const auto base=measure<paq6next::ByteContextModel>(data);
 const auto hier=measure<paq6next::HierarchicalContextExpertModel>(data);
 if(!base.roundtrip||!hier.roundtrip)throw std::runtime_error("round-trip failure: "+name);
 const auto delta=data.empty()?0.0:100.0*(static_cast<double>(base.packed)-static_cast<double>(hier.packed))/static_cast<double>(base.packed);
 std::cout<<std::left<<std::setw(18)<<name<<std::right<<std::setw(10)<<data.size()
 <<std::setw(12)<<base.packed<<std::setw(12)<<hier.packed<<std::setw(10)<<std::fixed<<std::setprecision(2)<<delta<<"%"
 <<std::setw(12)<<std::setprecision(1)<<base.encode_ms<<std::setw(12)<<hier.encode_ms
 <<std::setw(12)<<base.decode_ms<<std::setw(12)<<hier.decode_ms<<"\n";
}
}
int main(){
 constexpr std::size_t N=256u*1024u;Bytes text,csv,json,repeat(N,'A'),numeric,random(N);
 const std::string t="PAQ6-Next is an experimental predictive compressor. Repeated patterns in structured text provide useful contexts.\n";
 const std::string c="2026-12-25,Truck-07,Customer-014,125.50,Delivered,North Yard\n";
 const std::string j="{\"date\":\"2026-12-25\",\"vehicle\":\"truck-07\",\"quantity\":125.5,\"status\":\"delivered\"}\n";
 const std::string n="000001,125.500,0.03125,65535,20261225,1\n";
 auto fill=[=](Bytes& out,const std::string& pattern){while(out.size()<N)out.insert(out.end(),pattern.begin(),pattern.end());out.resize(N);};
 fill(text,t);fill(csv,c);fill(json,j);fill(numeric,n);
 std::mt19937 rng(0x50364E58u);for(auto& b:random)b=static_cast<std::uint8_t>(rng());
 std::cout<<"A/B arithmetic-coded model comparison (synthetic, deterministic)\n"
 <<"Positive delta means hierarchical model used fewer payload bytes than first-order baseline.\n"
 <<std::left<<std::setw(18)<<"Dataset"<<std::right<<std::setw(10)<<"Input"<<std::setw(12)<<"Base bytes"<<std::setw(12)<<"Hier bytes"<<std::setw(10)<<"Gain"<<std::setw(12)<<"Base enc"<<std::setw(12)<<"Hier enc"<<std::setw(12)<<"Base dec"<<std::setw(12)<<"Hier dec"<<"\n";
 report("repeated-byte",repeat);report("plain-text",text);report("CSV-like",csv);report("JSON-like",json);report("numeric",numeric);report("random",random);
 std::cout<<"Hierarchical model table bytes (excluding vector allocator): "<<(paq6next::HierarchicalContextExpertModel::ExpertCount*paq6next::HierarchicalContextExpertModel::ContextCount*8u*sizeof(std::uint16_t))<<"\n";
}
