#include "paq6next/lzma2_engine.hpp"
#include "Alloc.h"
#include "Lzma2Dec.h"
#include "Lzma2Enc.h"
#include <limits>
#include <new>
#include <stdexcept>
#include <string>
namespace paq6next::lzma2 {
namespace {
struct OutputStream { ISeqOutStream vt{}; std::vector<std::uint8_t>* bytes{}; };
size_t write_output(ISeqOutStreamPtr stream, const void* data, size_t size) {
    auto* self = reinterpret_cast<OutputStream*>(const_cast<ISeqOutStream*>(stream));
    if (size == 0) return 0;
    if (!data || !self || !self->bytes) return 0;
    try {
        const auto* p = static_cast<const std::uint8_t*>(data);
        self->bytes->insert(self->bytes->end(), p, p + size);
        return size;
    } catch (...) { return 0; }
}
void check(SRes r, const char* op) {
    if (r != SZ_OK) throw std::runtime_error(std::string("LZMA2 ") + op +
        " failed (SDK error " + std::to_string(r) + ")");
}
}
Encoded encode(std::span<const std::uint8_t> input, int level,
               std::uint32_t dictionary_bytes) {
    if (level < 0 || level > 9) throw std::invalid_argument("LZMA2 level must be 0..9");
    if (dictionary_bytes < (1u << 12) || dictionary_bytes > (1u << 27))
        throw std::invalid_argument("LZMA2 dictionary must be 4 KiB..128 MiB");
    CLzma2EncProps props; Lzma2EncProps_Init(&props);
    props.lzmaProps.level = level;
    props.lzmaProps.dictSize = dictionary_bytes;
    props.lzmaProps.numThreads = 1;
    props.numBlockThreads_Reduced = props.numBlockThreads_Max = props.numTotalThreads = 1;
    auto* enc = Lzma2Enc_Create(&g_Alloc, &g_Alloc);
    if (!enc) throw std::bad_alloc();
    struct Guard { CLzma2EncHandle p; ~Guard(){ Lzma2Enc_Destroy(p); } } guard{enc};
    check(Lzma2Enc_SetProps(enc, &props), "property setup");
    Lzma2Enc_SetDataSize(enc, static_cast<UInt64>(input.size()));
    Encoded result; result.properties = Lzma2Enc_WriteProperties(enc);
    OutputStream out; out.vt.Write = write_output; out.bytes = &result.bytes;
    size_t unused = 0;
    static const std::uint8_t empty_input = 0;
    const auto* input_data = input.empty() ? &empty_input : input.data();
    check(Lzma2Enc_Encode2(enc, &out.vt, nullptr, &unused, nullptr,
                           input_data, input.size(), nullptr), "encoding");
    return result;
}
std::vector<std::uint8_t> decode(std::uint8_t properties,
    std::span<const std::uint8_t> input, std::uint64_t expected_size,
    std::uint64_t max_output_bytes) {
    if (expected_size > max_output_bytes ||
        expected_size > static_cast<std::uint64_t>(std::numeric_limits<size_t>::max()))
        throw std::length_error("LZMA2 output exceeds configured limit");
    if (properties > 40) throw std::invalid_argument("Invalid LZMA2 properties byte");
    std::vector<std::uint8_t> output(static_cast<size_t>(expected_size));
    SizeT out_size = output.size(), in_size = input.size();
    ELzmaStatus status = LZMA_STATUS_NOT_SPECIFIED;
    static std::uint8_t empty_buffer = 0;
    auto* output_data = output.empty() ? &empty_buffer : output.data();
    const auto* input_data = input.empty() ? &empty_buffer : input.data();
    check(Lzma2Decode(output_data, &out_size, input_data, &in_size, properties,
                      LZMA_FINISH_END, &status, &g_Alloc), "decoding");
    if (out_size != output.size() || in_size != input.size() ||
        status != LZMA_STATUS_FINISHED_WITH_MARK)
        throw std::runtime_error("LZMA2 stream size or end marker mismatch");
    return output;
}
} // namespace paq6next::lzma2
