#include "paq6next/arithmetic_coder.hpp"
#include <stdexcept>
#include <utility>
namespace paq6next {
namespace {
constexpr std::uint32_t Half=0x80000000u, Quarter=0x40000000u, ThreeQuarters=0xC0000000u;
constexpr std::uint64_t Scale=65536u;
}
void ArithmeticEncoder::emit(bool bit) {
    current_byte_=static_cast<std::uint8_t>((current_byte_<<1u)|(bit?1u:0u));
    if (++bits_in_byte_==8u) { bytes_.push_back(current_byte_); current_byte_=0; bits_in_byte_=0; }
}
void ArithmeticEncoder::emit_with_pending(bool bit) {
    emit(bit);
    while (pending_!=0u) { emit(!bit); --pending_; }
}
void ArithmeticEncoder::encode_bit(bool bit, std::uint16_t p_zero) {
    if (finished_) throw std::logic_error("encode_bit after finish");
    if (p_zero==0u) p_zero=1u;
    const std::uint64_t range=static_cast<std::uint64_t>(high_)-low_+1u;
    const std::uint64_t zero_range=(range*p_zero)/Scale;
    const std::uint32_t split=static_cast<std::uint32_t>(static_cast<std::uint64_t>(low_)+zero_range-1u);
    if (!bit) high_=split; else low_=split+1u;
    for (;;) {
        if (high_<Half) emit_with_pending(false);
        else if (low_>=Half) { emit_with_pending(true); low_-=Half; high_-=Half; }
        else if (low_>=Quarter && high_<ThreeQuarters) { ++pending_; low_-=Quarter; high_-=Quarter; }
        else break;
        low_<<=1u; high_=(high_<<1u)|1u;
    }
}
std::vector<std::uint8_t> ArithmeticEncoder::finish() {
    if (finished_) throw std::logic_error("finish called more than once");
    ++pending_; emit_with_pending(low_<Quarter?false:true);
    if (bits_in_byte_!=0u) { current_byte_=static_cast<std::uint8_t>(current_byte_<<(8u-bits_in_byte_)); bytes_.push_back(current_byte_); }
    finished_=true; return std::move(bytes_);
}
ArithmeticDecoder::ArithmeticDecoder(std::span<const std::uint8_t> input) noexcept : input_(input) {
    for (unsigned i=0;i<32u;++i) code_=(code_<<1u)|(read_bit()?1u:0u);
}
bool ArithmeticDecoder::read_bit() noexcept {
    if (bit_position_>=input_.size()*8u) { ++bit_position_; return false; }
    const auto bi=bit_position_/8u;
    const auto shift=7u-static_cast<unsigned>(bit_position_%8u);
    ++bit_position_; return ((input_[bi]>>shift)&1u)!=0u;
}
bool ArithmeticDecoder::decode_bit(std::uint16_t p_zero) noexcept {
    if (p_zero==0u) p_zero=1u;
    const std::uint64_t range=static_cast<std::uint64_t>(high_)-low_+1u;
    const std::uint64_t zero_range=(range*p_zero)/Scale;
    const std::uint32_t split=static_cast<std::uint32_t>(static_cast<std::uint64_t>(low_)+zero_range-1u);
    bool bit;
    if (code_<=split) { bit=false; high_=split; }
    else { bit=true; low_=split+1u; }
    for (;;) {
        if (high_<Half) { }
        else if (low_>=Half) { code_-=Half; low_-=Half; high_-=Half; }
        else if (low_>=Quarter && high_<ThreeQuarters) { code_-=Quarter; low_-=Quarter; high_-=Quarter; }
        else break;
        low_<<=1u; high_=(high_<<1u)|1u; code_=(code_<<1u)|(read_bit()?1u:0u);
    }
    return bit;
}
} // namespace paq6next
