#include "paq6next/arithmetic_coder.hpp"
#include <algorithm>
#include <cstdint>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

int main() {
    std::vector<bool> bits;
    for (std::size_t i=0;i<200000u;++i)
        bits.push_back(((i*17u+i/11u)^(i>>3u))%7u<3u);
    std::vector<std::uint8_t> probabilities(bits.size());
    for (std::size_t i=0;i<probabilities.size();++i)
        probabilities[i]=static_cast<std::uint8_t>(1u+(i*29u)%255u);

    paq6next::ArithmeticEncoder memory_encoder;
    std::ostringstream stream_output(std::ios::out|std::ios::binary);
    paq6next::ArithmeticEncoder stream_encoder(stream_output);
    for (std::size_t i=0;i<bits.size();++i) {
        const auto p=static_cast<std::uint16_t>(probabilities[i]*256u);
        memory_encoder.encode_bit(bits[i],p);
        stream_encoder.encode_bit(bits[i],p);
    }
    const auto memory_payload=memory_encoder.finish();
    (void)stream_encoder.finish();
    const auto stream_payload=stream_output.str();
    if (stream_payload.size()!=memory_payload.size() ||
        !std::equal(memory_payload.begin(),memory_payload.end(),
                    reinterpret_cast<const std::uint8_t*>(stream_payload.data()))) {
        std::cerr<<"Stream encoder differs from in-memory encoder.\n"; return 1;
    }

    std::istringstream stream_input(stream_payload,std::ios::in|std::ios::binary);
    paq6next::ArithmeticDecoder decoder(stream_input,stream_payload.size());
    for (std::size_t i=0;i<bits.size();++i) {
        const auto p=static_cast<std::uint16_t>(probabilities[i]*256u);
        if (decoder.decode_bit(p)!=bits[i]) {
            std::cerr<<"Stream decoder mismatch at bit "<<i<<".\n"; return 1;
        }
    }
    if (!decoder.input_valid()) {
        std::cerr<<"Stream decoder unexpectedly encountered truncated input.\n"; return 1;
    }

    std::string truncated=stream_payload.substr(0,stream_payload.size()/2u);
    std::istringstream short_input(truncated,std::ios::in|std::ios::binary);
    paq6next::ArithmeticDecoder short_decoder(short_input,stream_payload.size());
    for (std::size_t i=0;i<bits.size();++i)
        (void)short_decoder.decode_bit(static_cast<std::uint16_t>(probabilities[i]*256u));
    if (short_decoder.input_valid()) {
        std::cerr<<"Truncated stream was not detected.\n"; return 1;
    }
    std::cout<<"Arithmetic stream coder tests passed.\n";
    return 0;
}
