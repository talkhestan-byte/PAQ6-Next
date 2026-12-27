#include "paq6next/archive.hpp"
#include "paq6next/lzma2_engine.hpp"

#include "paq6next/adaptive_bit_model.hpp"
#include "paq6next/adaptive_probability_mixer.hpp"
#include "paq6next/arithmetic_coder.hpp"
#include "paq6next/byte_context_model.hpp"
#include "paq6next/run_length_model.hpp"
#include "paq6next/secondary_symbol_estimator.hpp"
#include "paq6next/second_order_byte_context_model.hpp"
#include "paq6next/logistic_gradient_mixer.hpp"
#include "paq6next/long_range_match_model.hpp"
#include "paq6next/fourth_order_byte_context_model.hpp"
#include "paq6next/word_context_model.hpp"
#include "paq6next/byte_delta_model.hpp"
#include "paq6next/text_structure_model.hpp"
#include "paq6next/match_continuation_model.hpp"
#include "paq6next/bit_position_mixer.hpp"
#include "paq6next/sparse_long_context_model.hpp"
#include "paq6next/multi_candidate_match_model.hpp"
#include "paq6next/data_type_model.hpp"
#include "paq6next/data_regime_mixer.hpp"
#include "paq6next/numeric_field_model.hpp"
#include "paq6next/utf8_structure_model.hpp"
#include "paq6next/adaptive_predictor_router.hpp"
#include "paq6next/bounded_match_predictor.hpp"

#include <array>
#include <limits>
#include <stdexcept>
#include <istream>
#include <ostream>

namespace paq6next {
namespace {
constexpr std::array<std::uint8_t, 4> Magic{'P', '6', 'N', 'X'};
constexpr std::uint16_t LegacyFormatVersion = 1u;
constexpr std::uint16_t PreviousFormatVersion = 3u;
constexpr std::uint16_t SseFormatVersion = 3u;
constexpr std::uint16_t FormatVersion = 13u;
constexpr std::uint16_t Lzma2FormatVersion = 14u;
constexpr std::size_t HeaderSize = 28u;

void append_u16(std::vector<std::uint8_t>& out, std::uint16_t value) {
    out.push_back(static_cast<std::uint8_t>(value));
    out.push_back(static_cast<std::uint8_t>(value >> 8u));
}
void append_u32(std::vector<std::uint8_t>& out, std::uint32_t value) {
    for (unsigned i = 0; i < 4u; ++i)
        out.push_back(static_cast<std::uint8_t>(value >> (i * 8u)));
}
void append_u64(std::vector<std::uint8_t>& out, std::uint64_t value) {
    for (unsigned i = 0; i < 8u; ++i)
        out.push_back(static_cast<std::uint8_t>(value >> (i * 8u)));
}
std::uint16_t read_u16(std::span<const std::uint8_t> in, std::size_t offset) {
    return static_cast<std::uint16_t>(in[offset]) |
           static_cast<std::uint16_t>(static_cast<std::uint16_t>(in[offset + 1u]) << 8u);
}
std::uint32_t read_u32(std::span<const std::uint8_t> in, std::size_t offset) {
    std::uint32_t value = 0u;
    for (unsigned i = 0; i < 4u; ++i)
        value |= static_cast<std::uint32_t>(in[offset + i]) << (i * 8u);
    return value;
}
std::uint64_t read_u64(std::span<const std::uint8_t> in, std::size_t offset) {
    std::uint64_t value = 0u;
    for (unsigned i = 0; i < 8u; ++i)
        value |= static_cast<std::uint64_t>(in[offset + i]) << (i * 8u);
    return value;
}
constexpr std::array<std::uint32_t, 256> make_crc32_table() noexcept {
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t i = 0; i < table.size(); ++i) {
        std::uint32_t value = i;
        for (unsigned bit = 0; bit < 8u; ++bit)
            value = (value >> 1u) ^ ((value & 1u) ? 0xEDB88320u : 0u);
        table[i] = value;
    }
    return table;
}
constexpr auto Crc32Table = make_crc32_table();

class Crc32State final {
public:
    void update(std::span<const std::uint8_t> data) noexcept {
        for (const auto byte : data)
            crc_ = (crc_ >> 8u) ^ Crc32Table[(crc_ ^ byte) & 0xFFu];
    }
    [[nodiscard]] std::uint32_t finish() const noexcept { return ~crc_; }
private:
    std::uint32_t crc_{0xFFFFFFFFu};
};
std::uint32_t crc32(std::span<const std::uint8_t> data) noexcept {
    Crc32State state;
    state.update(data);
    return state.finish();
}

class V7EncoderState final {
public:
    void process(std::span<const std::uint8_t> input, ArithmeticEncoder& encoder) {
        for (const auto byte : input) {
            for (int i = 7; i >= 0; --i) {
                const bool bit = ((byte >> i) & 1u) != 0u;
                const std::array<std::uint16_t, 7> predictions{
                    global_model_.probability_zero(), context_model_.probability_zero(),
                    second_order_model_.probability_zero(), run_model_.probability_zero(),
                    match_model_.probability_zero(static_cast<unsigned>(7 - i)),
                    fourth_order_model_.probability_zero(static_cast<unsigned>(7 - i)),
                    word_model_.probability_zero(static_cast<unsigned>(7 - i))
                };
                const auto mixed_p = mixer_.mix(predictions);
                const auto context = static_cast<std::size_t>(7 - i);
                encoder.encode_bit(bit, sse_.estimate(mixed_p, context));
                sse_.update(mixed_p, context, bit);
                mixer_.update(predictions, bit, mixed_p);
                global_model_.update(bit);
                context_model_.update(bit);
                second_order_model_.update(bit);
                run_model_.update(bit);
                match_model_.update(bit);
                fourth_order_model_.update(bit);
                word_model_.update(bit);
            }
        }
    }
private:
    AdaptiveBitModel global_model_;
    ByteContextModel context_model_;
    SecondOrderByteContextModel second_order_model_;
    RunLengthModel run_model_;
    LogisticGradientMixer<7> mixer_;
    LongRangeMatchModel match_model_;
    FourthOrderByteContextModel fourth_order_model_;
    WordContextModel word_model_;
    SecondarySymbolEstimator sse_;
};
class V8EncoderState final {
public:
    void process(std::span<const std::uint8_t> input, ArithmeticEncoder& encoder) {
        for (const auto byte : input) {
            for (int i = 7; i >= 0; --i) {
                const bool bit = ((byte >> i) & 1u) != 0u;
                const std::array<std::uint16_t, 8> predictions{
                    global_model_.probability_zero(), context_model_.probability_zero(),
                    second_order_model_.probability_zero(), run_model_.probability_zero(),
                    match_model_.probability_zero(static_cast<unsigned>(7 - i)),
                    fourth_order_model_.probability_zero(static_cast<unsigned>(7 - i)),
                    word_model_.probability_zero(static_cast<unsigned>(7 - i)),
                    delta_model_.probability_zero(static_cast<unsigned>(7 - i))
                };
                const auto mixed_p = mixer_.mix(predictions);
                const auto context = static_cast<std::size_t>(7 - i);
                encoder.encode_bit(bit, sse_.estimate(mixed_p, context));
                sse_.update(mixed_p, context, bit);
                mixer_.update(predictions, bit, mixed_p);
                global_model_.update(bit);
                context_model_.update(bit);
                second_order_model_.update(bit);
                run_model_.update(bit);
                match_model_.update(bit);
                fourth_order_model_.update(bit);
                word_model_.update(bit);
                delta_model_.update(bit);
            }
        }
    }
private:
    AdaptiveBitModel global_model_;
    ByteContextModel context_model_;
    SecondOrderByteContextModel second_order_model_;
    RunLengthModel run_model_;
    LogisticGradientMixer<8> mixer_;
    LongRangeMatchModel match_model_;
    FourthOrderByteContextModel fourth_order_model_;
    WordContextModel word_model_;
    ByteDeltaModel delta_model_;
    SecondarySymbolEstimator sse_;
};
class V9EncoderState final {
public:
    void process(std::span<const std::uint8_t> input, ArithmeticEncoder& encoder) {
        for (const auto byte : input) {
            for (int i = 7; i >= 0; --i) {
                const bool bit = ((byte >> i) & 1u) != 0u;
                const auto bit_index = static_cast<unsigned>(7 - i);
                const std::array<std::uint16_t, 10> predictions{
                    global_model_.probability_zero(), context_model_.probability_zero(),
                    second_order_model_.probability_zero(), run_model_.probability_zero(),
                    long_match_model_.probability_zero(bit_index),
                    fourth_order_model_.probability_zero(bit_index),
                    word_model_.probability_zero(bit_index), delta_model_.probability_zero(bit_index),
                    text_model_.probability_zero(bit_index), continuation_model_.probability_zero(bit_index)
                };
                const auto mixed_p = mixer_.mix(predictions, bit_index);
                encoder.encode_bit(bit, sse_.estimate(mixed_p, bit_index));
                sse_.update(mixed_p, bit_index, bit);
                mixer_.update(predictions, bit, mixed_p, bit_index);
                global_model_.update(bit); context_model_.update(bit);
                second_order_model_.update(bit); run_model_.update(bit);
                long_match_model_.update(bit); fourth_order_model_.update(bit);
                word_model_.update(bit); delta_model_.update(bit);
                text_model_.update(bit); continuation_model_.update(bit);
            }
        }
    }
private:
    AdaptiveBitModel global_model_;
    ByteContextModel context_model_;
    SecondOrderByteContextModel second_order_model_;
    RunLengthModel run_model_;
    LongRangeMatchModel long_match_model_;
    FourthOrderByteContextModel fourth_order_model_;
    WordContextModel word_model_;
    ByteDeltaModel delta_model_;
    TextStructureModel text_model_;
    MatchContinuationModel continuation_model_;
    BitPositionMixer<10> mixer_;
    SecondarySymbolEstimator sse_;
};
class V10EncoderState final {
public:
    void process(std::span<const std::uint8_t> input, ArithmeticEncoder& encoder) {
        for (const auto byte : input) {
            for (int i = 7; i >= 0; --i) {
                const bool bit = ((byte >> i) & 1u) != 0u;
                const auto bit_index = static_cast<unsigned>(7 - i);
                const std::array<std::uint16_t, 12> predictions{
                    global_model_.probability_zero(), context_model_.probability_zero(),
                    second_order_model_.probability_zero(), run_model_.probability_zero(),
                    long_match_model_.probability_zero(bit_index),
                    fourth_order_model_.probability_zero(bit_index),
                    word_model_.probability_zero(bit_index), delta_model_.probability_zero(bit_index),
                    text_model_.probability_zero(bit_index), continuation_model_.probability_zero(bit_index),
                    sparse_model_.probability_zero(bit_index), multi_match_model_.probability_zero(bit_index)
                };
                const auto mixed_p = mixer_.mix(predictions, bit_index);
                encoder.encode_bit(bit, sse_.estimate(mixed_p, bit_index));
                sse_.update(mixed_p, bit_index, bit);
                mixer_.update(predictions, bit, mixed_p, bit_index);
                global_model_.update(bit); context_model_.update(bit);
                second_order_model_.update(bit); run_model_.update(bit);
                long_match_model_.update(bit); fourth_order_model_.update(bit);
                word_model_.update(bit); delta_model_.update(bit);
                text_model_.update(bit); continuation_model_.update(bit);
                sparse_model_.update(bit); multi_match_model_.update(bit);
            }
        }
    }
private:
    AdaptiveBitModel global_model_;
    ByteContextModel context_model_;
    SecondOrderByteContextModel second_order_model_;
    RunLengthModel run_model_;
    LongRangeMatchModel long_match_model_;
    FourthOrderByteContextModel fourth_order_model_;
    WordContextModel word_model_;
    ByteDeltaModel delta_model_;
    TextStructureModel text_model_;
    MatchContinuationModel continuation_model_;
    SparseLongContextModel sparse_model_;
    MultiCandidateMatchModel multi_match_model_;
    BitPositionMixer<12> mixer_;
    SecondarySymbolEstimator sse_;
};

class V11EncoderState final {
public:
 void process(std::span<const std::uint8_t> input, ArithmeticEncoder& encoder) {
  for (const auto byte : input) for (int i=7;i>=0;--i) {
   const bool bit=((byte>>i)&1u)!=0u; const auto bp=static_cast<unsigned>(7-i); const auto regime=data_model_.regime();
   const std::array<std::uint16_t,13> p{global_model_.probability_zero(),context_model_.probability_zero(),second_order_model_.probability_zero(),run_model_.probability_zero(),long_match_model_.probability_zero(bp),fourth_order_model_.probability_zero(bp),word_model_.probability_zero(bp),delta_model_.probability_zero(bp),text_model_.probability_zero(bp),continuation_model_.probability_zero(bp),sparse_model_.probability_zero(bp),multi_match_model_.probability_zero(bp),data_model_.probability_zero(bp)};
   const auto mixed=mixer_.mix(p,regime,bp); encoder.encode_bit(bit,sse_.estimate(mixed,bp)); sse_.update(mixed,bp,bit); mixer_.update(p,bit,mixed,regime,bp);
   global_model_.update(bit); context_model_.update(bit); second_order_model_.update(bit); run_model_.update(bit); long_match_model_.update(bit); fourth_order_model_.update(bit); word_model_.update(bit); delta_model_.update(bit); text_model_.update(bit); continuation_model_.update(bit); sparse_model_.update(bit); multi_match_model_.update(bit); data_model_.update(bit);
  }
 }
private:
 AdaptiveBitModel global_model_; ByteContextModel context_model_; SecondOrderByteContextModel second_order_model_; RunLengthModel run_model_; LongRangeMatchModel long_match_model_; FourthOrderByteContextModel fourth_order_model_; WordContextModel word_model_; ByteDeltaModel delta_model_; TextStructureModel text_model_; MatchContinuationModel continuation_model_; SparseLongContextModel sparse_model_; MultiCandidateMatchModel multi_match_model_; DataTypeModel data_model_; DataRegimeMixer<13> mixer_; SecondarySymbolEstimator sse_;
};
class V12EncoderState final {
public:
 void process(std::span<const std::uint8_t> input, ArithmeticEncoder& encoder) {
  for (const auto byte : input) for (int i=7;i>=0;--i) {
   const bool bit=((byte>>i)&1u)!=0u; const auto bp=static_cast<unsigned>(7-i); const auto regime=data_model_.regime();
   const std::array<std::uint16_t,15> p{global_model_.probability_zero(),context_model_.probability_zero(),second_order_model_.probability_zero(),run_model_.probability_zero(),long_match_model_.probability_zero(bp),fourth_order_model_.probability_zero(bp),word_model_.probability_zero(bp),delta_model_.probability_zero(bp),text_model_.probability_zero(bp),continuation_model_.probability_zero(bp),sparse_model_.probability_zero(bp),multi_match_model_.probability_zero(bp),data_model_.probability_zero(bp),numeric_model_.probability_zero(bp),utf8_model_.probability_zero(bp)};
   const auto routed=router_.route(p,regime,bp); const auto mixed=mixer_.mix(routed,regime,bp);
   encoder.encode_bit(bit,sse_.estimate(mixed,bp)); sse_.update(mixed,bp,bit); mixer_.update(routed,bit,mixed,regime,bp); router_.update(p,bit,regime,bp);
   global_model_.update(bit); context_model_.update(bit); second_order_model_.update(bit); run_model_.update(bit); long_match_model_.update(bit); fourth_order_model_.update(bit); word_model_.update(bit); delta_model_.update(bit); text_model_.update(bit); continuation_model_.update(bit); sparse_model_.update(bit); multi_match_model_.update(bit); data_model_.update(bit); numeric_model_.update(bit); utf8_model_.update(bit);
  }
 }
private:
 AdaptiveBitModel global_model_; ByteContextModel context_model_; SecondOrderByteContextModel second_order_model_; RunLengthModel run_model_; LongRangeMatchModel long_match_model_; FourthOrderByteContextModel fourth_order_model_; WordContextModel word_model_; ByteDeltaModel delta_model_; TextStructureModel text_model_; MatchContinuationModel continuation_model_; SparseLongContextModel sparse_model_; MultiCandidateMatchModel multi_match_model_; DataTypeModel data_model_; NumericFieldModel numeric_model_; Utf8StructureModel utf8_model_; AdaptivePredictorRouter<15,DataTypeModel::RegimeCount> router_; DataRegimeMixer<15> mixer_; SecondarySymbolEstimator sse_;
};

class V13EncoderState final {
public:
 void process(std::span<const std::uint8_t> input, ArithmeticEncoder& encoder) {
  for (const auto byte : input) for (int i=7;i>=0;--i) {
   const bool bit=((byte>>i)&1u)!=0u; const auto bp=static_cast<unsigned>(7-i); const auto regime=data_model_.regime();
   const std::array<std::uint16_t,16> p{global_model_.probability_zero(),context_model_.probability_zero(),second_order_model_.probability_zero(),run_model_.probability_zero(),long_match_model_.probability_zero(bp),fourth_order_model_.probability_zero(bp),word_model_.probability_zero(bp),delta_model_.probability_zero(bp),text_model_.probability_zero(bp),continuation_model_.probability_zero(bp),sparse_model_.probability_zero(bp),multi_match_model_.probability_zero(bp),data_model_.probability_zero(bp),numeric_model_.probability_zero(bp),utf8_model_.probability_zero(bp),match_index_.probability_zero(bp)};
   const auto routed=router_.route(p,regime,bp); const auto mixed=mixer_.mix(routed,regime,bp);
   encoder.encode_bit(bit,sse_.estimate(mixed,bp)); sse_.update(mixed,bp,bit); mixer_.update(routed,bit,mixed,regime,bp); router_.update(p,bit,regime,bp);
   global_model_.update(bit); context_model_.update(bit); second_order_model_.update(bit); run_model_.update(bit); long_match_model_.update(bit); fourth_order_model_.update(bit); word_model_.update(bit); delta_model_.update(bit); text_model_.update(bit); continuation_model_.update(bit); sparse_model_.update(bit); multi_match_model_.update(bit); data_model_.update(bit); numeric_model_.update(bit); utf8_model_.update(bit); match_index_.update(bit);
  }
 }
private:
 AdaptiveBitModel global_model_; ByteContextModel context_model_; SecondOrderByteContextModel second_order_model_; RunLengthModel run_model_; LongRangeMatchModel long_match_model_; FourthOrderByteContextModel fourth_order_model_; WordContextModel word_model_; ByteDeltaModel delta_model_; TextStructureModel text_model_; MatchContinuationModel continuation_model_; SparseLongContextModel sparse_model_; MultiCandidateMatchModel multi_match_model_; DataTypeModel data_model_; NumericFieldModel numeric_model_; Utf8StructureModel utf8_model_; BoundedMatchPredictor match_index_; AdaptivePredictorRouter<16,DataTypeModel::RegimeCount> router_; DataRegimeMixer<16> mixer_; SecondarySymbolEstimator sse_;
};

void encode_payload(std::span<const std::uint8_t> input, ArithmeticEncoder& encoder) {
    V13EncoderState state;
    state.process(input, encoder);
}
std::vector<std::uint8_t> make_header(std::uint64_t original_size,
                                      std::uint64_t payload_size,
                                      std::uint32_t checksum) {
    std::vector<std::uint8_t> header;
    header.reserve(HeaderSize);
    header.insert(header.end(), Magic.begin(), Magic.end());
    append_u16(header, FormatVersion);
    append_u16(header, 0u);
    append_u64(header, original_size);
    append_u64(header, payload_size);
    append_u32(header, checksum);
    return header;
}
template <typename Emit>
void decode_payload(std::uint16_t archive_version, std::uint64_t original_size,
                    ArithmeticDecoder& decoder, Emit&& emit) {
    if (archive_version == LegacyFormatVersion) {
        // Preserve the original P6NX v1 predictor so existing archives remain readable.
        AdaptiveBitModel global_model;
        ByteContextModel context_model;
        AdaptiveProbabilityMixer mixer{128u, 1u};
        RunLengthModel run_model;
        for (std::uint64_t i = 0; i < original_size; ++i) {
            std::uint8_t byte = 0u;
            for (unsigned bit_index = 0; bit_index < 8u; ++bit_index) {
                const auto global_p = global_model.probability_zero();
                const auto byte_context_p = context_model.probability_zero();
                const auto run_p = run_model.probability_zero();
                const auto context_p = static_cast<std::uint16_t>(
                    (static_cast<std::uint32_t>(byte_context_p) * 3u + run_p + 2u) / 4u);
                const bool bit = decoder.decode_bit(mixer.mix(global_p, context_p));
                mixer.update(global_p, context_p, bit);
                global_model.update(bit);
                context_model.update(bit);
                run_model.update(bit);
                byte = static_cast<std::uint8_t>((byte << 1u) | (bit ? 1u : 0u));
            }
            emit(byte);
        }
    } else if (archive_version <= PreviousFormatVersion) {
        // Preserve the exact v2/v3 context-mixing decoder for existing archives.
        AdaptiveBitModel global_model;
        ByteContextModel context_model;
        SecondOrderByteContextModel second_order_model;
        AdaptiveProbabilityMixer order_mixer{128u, 1u};
        AdaptiveProbabilityMixer mixer{128u, 1u};
        RunLengthModel run_model;
        SecondarySymbolEstimator sse;
        for (std::uint64_t i = 0; i < original_size; ++i) {
            std::uint8_t byte = 0u;
            for (unsigned bit_index = 0; bit_index < 8u; ++bit_index) {
                const auto global_p = global_model.probability_zero();
                const auto byte_context_p = context_model.probability_zero();
                const auto second_order_p = second_order_model.probability_zero();
                const auto order_p = order_mixer.mix(byte_context_p, second_order_p);
                const auto run_p = run_model.probability_zero();
                const auto context_p = static_cast<std::uint16_t>(
                    (static_cast<std::uint32_t>(order_p) * 3u + run_p + 2u) / 4u);
                const auto mixed_p = mixer.mix(global_p, context_p);
                const auto final_p = archive_version == SseFormatVersion
                    ? sse.estimate(mixed_p, bit_index) : mixed_p;
                const bool bit = decoder.decode_bit(final_p);
                if (archive_version == SseFormatVersion) sse.update(mixed_p, bit_index, bit);
                mixer.update(global_p, context_p, bit);
                order_mixer.update(byte_context_p, second_order_p, bit);
                global_model.update(bit);
                context_model.update(bit);
                second_order_model.update(bit);
                run_model.update(bit);
                byte = static_cast<std::uint8_t>((byte << 1u) | (bit ? 1u : 0u));
            }
            emit(byte);
        }
    } else if (archive_version == 4u) {
        // P6NX v4: logistic gradient mixing followed by adaptive SSE.
        AdaptiveBitModel global_model;
        ByteContextModel context_model;
        SecondOrderByteContextModel second_order_model;
        RunLengthModel run_model;
        LogisticGradientMixer<4> mixer;
        SecondarySymbolEstimator sse;
        for (std::uint64_t i = 0; i < original_size; ++i) {
            std::uint8_t byte = 0u;
            for (unsigned bit_index = 0; bit_index < 8u; ++bit_index) {
                const std::array<std::uint16_t, 4> predictions{
                    global_model.probability_zero(),
                    context_model.probability_zero(),
                    second_order_model.probability_zero(),
                    run_model.probability_zero()
                };
                const auto mixed_p = mixer.mix(predictions);
                const auto final_p = sse.estimate(mixed_p, bit_index);
                const bool bit = decoder.decode_bit(final_p);
                sse.update(mixed_p, bit_index, bit);
                mixer.update(predictions, bit, mixed_p);
                global_model.update(bit);
                context_model.update(bit);
                second_order_model.update(bit);
                run_model.update(bit);
                byte = static_cast<std::uint8_t>((byte << 1u) | (bit ? 1u : 0u));
            }
            emit(byte);
        }
    } else if (archive_version == 5u) {
        // P6NX v5 adds a hashed long-range match predictor to the v4 ensemble.
        AdaptiveBitModel global_model;
        ByteContextModel context_model;
        SecondOrderByteContextModel second_order_model;
        RunLengthModel run_model;
        LongRangeMatchModel match_model;
        LogisticGradientMixer<5> mixer;
        SecondarySymbolEstimator sse;
        for (std::uint64_t i = 0; i < original_size; ++i) {
            std::uint8_t byte = 0u;
            for (unsigned bit_index = 0; bit_index < 8u; ++bit_index) {
                const std::array<std::uint16_t, 5> predictions{
                    global_model.probability_zero(),
                    context_model.probability_zero(),
                    second_order_model.probability_zero(),
                    run_model.probability_zero(),
                    match_model.probability_zero(bit_index)
                };
                const auto mixed_p = mixer.mix(predictions);
                const auto final_p = sse.estimate(mixed_p, bit_index);
                const bool bit = decoder.decode_bit(final_p);
                sse.update(mixed_p, bit_index, bit);
                mixer.update(predictions, bit, mixed_p);
                global_model.update(bit);
                context_model.update(bit);
                second_order_model.update(bit);
                run_model.update(bit);
                match_model.update(bit);
                byte = static_cast<std::uint8_t>((byte << 1u) | (bit ? 1u : 0u));
            }
            emit(byte);
        }
    } else if (archive_version == 6u) {
        // P6NX v6 adds a hashed fourth-order byte-context predictor to v5.
        AdaptiveBitModel global_model;
        ByteContextModel context_model;
        SecondOrderByteContextModel second_order_model;
        RunLengthModel run_model;
        LongRangeMatchModel match_model;
        FourthOrderByteContextModel fourth_order_model;
        LogisticGradientMixer<6> mixer;
        SecondarySymbolEstimator sse;
        for (std::uint64_t i = 0; i < original_size; ++i) {
            std::uint8_t byte = 0u;
            for (unsigned bit_index = 0; bit_index < 8u; ++bit_index) {
                const std::array<std::uint16_t, 6> predictions{
                    global_model.probability_zero(),
                    context_model.probability_zero(),
                    second_order_model.probability_zero(),
                    run_model.probability_zero(),
                    match_model.probability_zero(bit_index),
                    fourth_order_model.probability_zero(bit_index)
                };
                const auto mixed_p = mixer.mix(predictions);
                const auto final_p = sse.estimate(mixed_p, bit_index);
                const bool bit = decoder.decode_bit(final_p);
                sse.update(mixed_p, bit_index, bit);
                mixer.update(predictions, bit, mixed_p);
                global_model.update(bit);
                context_model.update(bit);
                second_order_model.update(bit);
                run_model.update(bit);
                match_model.update(bit);
                fourth_order_model.update(bit);
                byte = static_cast<std::uint8_t>((byte << 1u) | (bit ? 1u : 0u));
            }
            emit(byte);
        }
    } else if (archive_version == 7u) {
        // P6NX v7 adds deterministic word/token context prediction to v6.
        AdaptiveBitModel global_model;
        ByteContextModel context_model;
        SecondOrderByteContextModel second_order_model;
        RunLengthModel run_model;
        LongRangeMatchModel match_model;
        FourthOrderByteContextModel fourth_order_model;
        WordContextModel word_model;
        LogisticGradientMixer<7> mixer;
        SecondarySymbolEstimator sse;
        for (std::uint64_t i = 0; i < original_size; ++i) {
            std::uint8_t byte = 0u;
            for (unsigned bit_index = 0; bit_index < 8u; ++bit_index) {
                const std::array<std::uint16_t, 7> predictions{
                    global_model.probability_zero(),
                    context_model.probability_zero(),
                    second_order_model.probability_zero(),
                    run_model.probability_zero(),
                    match_model.probability_zero(bit_index),
                    fourth_order_model.probability_zero(bit_index),
                    word_model.probability_zero(bit_index)
                };
                const auto mixed_p = mixer.mix(predictions);
                const auto final_p = sse.estimate(mixed_p, bit_index);
                const bool bit = decoder.decode_bit(final_p);
                sse.update(mixed_p, bit_index, bit);
                mixer.update(predictions, bit, mixed_p);
                global_model.update(bit);
                context_model.update(bit);
                second_order_model.update(bit);
                run_model.update(bit);
                match_model.update(bit);
                fourth_order_model.update(bit);
                word_model.update(bit);
                byte = static_cast<std::uint8_t>((byte << 1u) | (bit ? 1u : 0u));
            }
            emit(byte);
        }
    } else if (archive_version == 8u) {
        // P6NX v8 adds a differential byte-transition predictor to v7.
        AdaptiveBitModel global_model;
        ByteContextModel context_model;
        SecondOrderByteContextModel second_order_model;
        RunLengthModel run_model;
        LongRangeMatchModel match_model;
        FourthOrderByteContextModel fourth_order_model;
        WordContextModel word_model;
        ByteDeltaModel delta_model;
        LogisticGradientMixer<8> mixer;
        SecondarySymbolEstimator sse;
        for (std::uint64_t i = 0; i < original_size; ++i) {
            std::uint8_t byte = 0u;
            for (unsigned bit_index = 0; bit_index < 8u; ++bit_index) {
                const std::array<std::uint16_t, 8> predictions{
                    global_model.probability_zero(),
                    context_model.probability_zero(),
                    second_order_model.probability_zero(),
                    run_model.probability_zero(),
                    match_model.probability_zero(bit_index),
                    fourth_order_model.probability_zero(bit_index),
                    word_model.probability_zero(bit_index),
                    delta_model.probability_zero(bit_index)
                };
                const auto mixed_p = mixer.mix(predictions);
                const auto final_p = sse.estimate(mixed_p, bit_index);
                const bool bit = decoder.decode_bit(final_p);
                sse.update(mixed_p, bit_index, bit);
                mixer.update(predictions, bit, mixed_p);
                global_model.update(bit);
                context_model.update(bit);
                second_order_model.update(bit);
                run_model.update(bit);
                match_model.update(bit);
                fourth_order_model.update(bit);
                word_model.update(bit);
                delta_model.update(bit);
                byte = static_cast<std::uint8_t>((byte << 1u) | (bit ? 1u : 0u));
            }
            emit(byte);
        }
    } else if (archive_version == 9u) {
        // P6NX v9 adds structured text and rolling-history match predictors,
        // with a separately trained mixer for each bit position.
        AdaptiveBitModel global_model;
        ByteContextModel context_model;
        SecondOrderByteContextModel second_order_model;
        RunLengthModel run_model;
        LongRangeMatchModel long_match_model;
        FourthOrderByteContextModel fourth_order_model;
        WordContextModel word_model;
        ByteDeltaModel delta_model;
        TextStructureModel text_model;
        MatchContinuationModel continuation_model;
        BitPositionMixer<10> mixer;
        SecondarySymbolEstimator sse;
        for (std::uint64_t i = 0; i < original_size; ++i) {
            std::uint8_t byte = 0u;
            for (unsigned bit_index = 0; bit_index < 8u; ++bit_index) {
                const std::array<std::uint16_t, 10> predictions{
                    global_model.probability_zero(), context_model.probability_zero(),
                    second_order_model.probability_zero(), run_model.probability_zero(),
                    long_match_model.probability_zero(bit_index),
                    fourth_order_model.probability_zero(bit_index),
                    word_model.probability_zero(bit_index), delta_model.probability_zero(bit_index),
                    text_model.probability_zero(bit_index), continuation_model.probability_zero(bit_index)
                };
                const auto mixed_p = mixer.mix(predictions, bit_index);
                const auto final_p = sse.estimate(mixed_p, bit_index);
                const bool bit = decoder.decode_bit(final_p);
                sse.update(mixed_p, bit_index, bit);
                mixer.update(predictions, bit, mixed_p, bit_index);
                global_model.update(bit); context_model.update(bit);
                second_order_model.update(bit); run_model.update(bit);
                long_match_model.update(bit); fourth_order_model.update(bit);
                word_model.update(bit); delta_model.update(bit);
                text_model.update(bit); continuation_model.update(bit);
                byte = static_cast<std::uint8_t>((byte << 1u) | (bit ? 1u : 0u));
            }
            emit(byte);
        }
    } else if (archive_version == 10u) {
        // P6NX v10: sparse long-context and four-candidate rolling match predictors.
        AdaptiveBitModel global_model;
        ByteContextModel context_model;
        SecondOrderByteContextModel second_order_model;
        RunLengthModel run_model;
        LongRangeMatchModel long_match_model;
        FourthOrderByteContextModel fourth_order_model;
        WordContextModel word_model;
        ByteDeltaModel delta_model;
        TextStructureModel text_model;
        MatchContinuationModel continuation_model;
        SparseLongContextModel sparse_model;
        MultiCandidateMatchModel multi_match_model;
        BitPositionMixer<12> mixer;
        SecondarySymbolEstimator sse;
        for (std::uint64_t i = 0; i < original_size; ++i) {
            std::uint8_t byte = 0u;
            for (unsigned bit_index = 0; bit_index < 8u; ++bit_index) {
                const std::array<std::uint16_t, 12> predictions{
                    global_model.probability_zero(), context_model.probability_zero(),
                    second_order_model.probability_zero(), run_model.probability_zero(),
                    long_match_model.probability_zero(bit_index),
                    fourth_order_model.probability_zero(bit_index),
                    word_model.probability_zero(bit_index), delta_model.probability_zero(bit_index),
                    text_model.probability_zero(bit_index), continuation_model.probability_zero(bit_index),
                    sparse_model.probability_zero(bit_index), multi_match_model.probability_zero(bit_index)
                };
                const auto mixed_p = mixer.mix(predictions, bit_index);
                const auto final_p = sse.estimate(mixed_p, bit_index);
                const bool bit = decoder.decode_bit(final_p);
                sse.update(mixed_p, bit_index, bit);
                mixer.update(predictions, bit, mixed_p, bit_index);
                global_model.update(bit); context_model.update(bit);
                second_order_model.update(bit); run_model.update(bit);
                long_match_model.update(bit); fourth_order_model.update(bit);
                word_model.update(bit); delta_model.update(bit);
                text_model.update(bit); continuation_model.update(bit);
                sparse_model.update(bit); multi_match_model.update(bit);
                byte = static_cast<std::uint8_t>((byte << 1u) | (bit ? 1u : 0u));
            }
            emit(byte);
        }
    } else if (archive_version == 11u) {
        AdaptiveBitModel global_model; ByteContextModel context_model; SecondOrderByteContextModel second_order_model; RunLengthModel run_model; LongRangeMatchModel long_match_model; FourthOrderByteContextModel fourth_order_model; WordContextModel word_model; ByteDeltaModel delta_model; TextStructureModel text_model; MatchContinuationModel continuation_model; SparseLongContextModel sparse_model; MultiCandidateMatchModel multi_match_model; DataTypeModel data_model; DataRegimeMixer<13> mixer; SecondarySymbolEstimator sse;
        for (std::uint64_t i=0;i<original_size;++i) { std::uint8_t byte=0u; for(unsigned bp=0;bp<8u;++bp) {
            const auto regime=data_model.regime(); const std::array<std::uint16_t,13> p{global_model.probability_zero(),context_model.probability_zero(),second_order_model.probability_zero(),run_model.probability_zero(),long_match_model.probability_zero(bp),fourth_order_model.probability_zero(bp),word_model.probability_zero(bp),delta_model.probability_zero(bp),text_model.probability_zero(bp),continuation_model.probability_zero(bp),sparse_model.probability_zero(bp),multi_match_model.probability_zero(bp),data_model.probability_zero(bp)};
            const auto mixed=mixer.mix(p,regime,bp); const auto final_p=sse.estimate(mixed,bp); const bool bit=decoder.decode_bit(final_p); sse.update(mixed,bp,bit); mixer.update(p,bit,mixed,regime,bp);
            global_model.update(bit); context_model.update(bit); second_order_model.update(bit); run_model.update(bit); long_match_model.update(bit); fourth_order_model.update(bit); word_model.update(bit); delta_model.update(bit); text_model.update(bit); continuation_model.update(bit); sparse_model.update(bit); multi_match_model.update(bit); data_model.update(bit); byte=static_cast<std::uint8_t>((byte<<1u)|(bit?1u:0u));
        } emit(byte); }
    } else if (archive_version == 12u) {
        AdaptiveBitModel global_model; ByteContextModel context_model; SecondOrderByteContextModel second_order_model; RunLengthModel run_model; LongRangeMatchModel long_match_model; FourthOrderByteContextModel fourth_order_model; WordContextModel word_model; ByteDeltaModel delta_model; TextStructureModel text_model; MatchContinuationModel continuation_model; SparseLongContextModel sparse_model; MultiCandidateMatchModel multi_match_model; DataTypeModel data_model; NumericFieldModel numeric_model; Utf8StructureModel utf8_model; AdaptivePredictorRouter<15,DataTypeModel::RegimeCount> router; DataRegimeMixer<15> mixer; SecondarySymbolEstimator sse;
        for (std::uint64_t i=0;i<original_size;++i) { std::uint8_t byte=0u; for(unsigned bp=0;bp<8u;++bp) {
            const auto regime=data_model.regime(); const std::array<std::uint16_t,15> p{global_model.probability_zero(),context_model.probability_zero(),second_order_model.probability_zero(),run_model.probability_zero(),long_match_model.probability_zero(bp),fourth_order_model.probability_zero(bp),word_model.probability_zero(bp),delta_model.probability_zero(bp),text_model.probability_zero(bp),continuation_model.probability_zero(bp),sparse_model.probability_zero(bp),multi_match_model.probability_zero(bp),data_model.probability_zero(bp),numeric_model.probability_zero(bp),utf8_model.probability_zero(bp)};
            const auto routed=router.route(p,regime,bp); const auto mixed=mixer.mix(routed,regime,bp); const auto final_p=sse.estimate(mixed,bp); const bool bit=decoder.decode_bit(final_p); sse.update(mixed,bp,bit); mixer.update(routed,bit,mixed,regime,bp); router.update(p,bit,regime,bp);
            global_model.update(bit); context_model.update(bit); second_order_model.update(bit); run_model.update(bit); long_match_model.update(bit); fourth_order_model.update(bit); word_model.update(bit); delta_model.update(bit); text_model.update(bit); continuation_model.update(bit); sparse_model.update(bit); multi_match_model.update(bit); data_model.update(bit); numeric_model.update(bit); utf8_model.update(bit); byte=static_cast<std::uint8_t>((byte<<1u)|(bit?1u:0u));
        } emit(byte); }
    } else {
        AdaptiveBitModel global_model; ByteContextModel context_model; SecondOrderByteContextModel second_order_model; RunLengthModel run_model; LongRangeMatchModel long_match_model; FourthOrderByteContextModel fourth_order_model; WordContextModel word_model; ByteDeltaModel delta_model; TextStructureModel text_model; MatchContinuationModel continuation_model; SparseLongContextModel sparse_model; MultiCandidateMatchModel multi_match_model; DataTypeModel data_model; NumericFieldModel numeric_model; Utf8StructureModel utf8_model; BoundedMatchPredictor match_index; AdaptivePredictorRouter<16,DataTypeModel::RegimeCount> router; DataRegimeMixer<16> mixer; SecondarySymbolEstimator sse;
        for (std::uint64_t i=0;i<original_size;++i) { std::uint8_t byte=0u; for(unsigned bp=0;bp<8u;++bp) {
            const auto regime=data_model.regime(); const std::array<std::uint16_t,16> p{global_model.probability_zero(),context_model.probability_zero(),second_order_model.probability_zero(),run_model.probability_zero(),long_match_model.probability_zero(bp),fourth_order_model.probability_zero(bp),word_model.probability_zero(bp),delta_model.probability_zero(bp),text_model.probability_zero(bp),continuation_model.probability_zero(bp),sparse_model.probability_zero(bp),multi_match_model.probability_zero(bp),data_model.probability_zero(bp),numeric_model.probability_zero(bp),utf8_model.probability_zero(bp),match_index.probability_zero(bp)};
            const auto routed=router.route(p,regime,bp); const auto mixed=mixer.mix(routed,regime,bp); const auto final_p=sse.estimate(mixed,bp); const bool bit=decoder.decode_bit(final_p); sse.update(mixed,bp,bit); mixer.update(routed,bit,mixed,regime,bp); router.update(p,bit,regime,bp);
            global_model.update(bit); context_model.update(bit); second_order_model.update(bit); run_model.update(bit); long_match_model.update(bit); fourth_order_model.update(bit); word_model.update(bit); delta_model.update(bit); text_model.update(bit); continuation_model.update(bit); sparse_model.update(bit); multi_match_model.update(bit); data_model.update(bit); numeric_model.update(bit); utf8_model.update(bit); match_index.update(bit); byte=static_cast<std::uint8_t>((byte<<1u)|(bit?1u:0u));
        } emit(byte); }
    }

}
} // namespace

std::vector<std::uint8_t> Archive::compress(std::span<const std::uint8_t> input, ArchiveCodec codec) {
    if (codec == ArchiveCodec::Paq6Next) return compress(input);
    if (codec != ArchiveCodec::Lzma2) throw std::invalid_argument("Unsupported P6NX codec");
    const auto packed = lzma2::encode(input);
    if (packed.bytes.size() >= std::vector<std::uint8_t>{}.max_size() - HeaderSize)
        throw std::length_error("LZMA2 payload is too large for the P6NX container");
    std::vector<std::uint8_t> result;
    result.reserve(HeaderSize + 1u + packed.bytes.size());
    result.insert(result.end(), Magic.begin(), Magic.end());
    append_u16(result, Lzma2FormatVersion);
    append_u16(result, 1u);
    append_u64(result, static_cast<std::uint64_t>(input.size()));
    append_u64(result, static_cast<std::uint64_t>(packed.bytes.size()) + 1u);
    append_u32(result, crc32(input));
    result.push_back(packed.properties); // LZMA2 dictionary property byte precedes the raw stream.
    result.insert(result.end(), packed.bytes.begin(), packed.bytes.end());
    return result;
}

std::vector<std::uint8_t> Archive::compress(std::span<const std::uint8_t> input) {
    ArithmeticEncoder encoder;
    encoder.reserve(input.size());
    encode_payload(input, encoder);
    const auto payload = encoder.finish();

    if (input.size() > std::numeric_limits<std::uint64_t>::max() ||
        payload.size() > std::numeric_limits<std::uint64_t>::max() ||
        payload.size() > std::vector<std::uint8_t>{}.max_size() - HeaderSize)
        throw std::length_error("Input is too large for the P6NX container");

    std::vector<std::uint8_t> result;
    result.reserve(HeaderSize + payload.size());
    result.insert(result.end(), Magic.begin(), Magic.end());
    append_u16(result, FormatVersion);
    append_u16(result, 0u); // flags reserved; must be zero in version 1
    append_u64(result, static_cast<std::uint64_t>(input.size()));
    append_u64(result, static_cast<std::uint64_t>(payload.size()));
    append_u32(result, crc32(input));
    result.insert(result.end(), payload.begin(), payload.end());
    return result;
}

void Archive::compress(std::istream& input, std::iostream& output,
                       ProgressCallback progress) {
    constexpr std::size_t ChunkSize = 64u * 1024u;
    const auto archive_start = output.tellp();
    if (archive_start == std::streampos(-1))
        throw std::runtime_error("Streaming archive output must be seekable");

    std::array<char, HeaderSize> placeholder{};
    output.write(placeholder.data(), static_cast<std::streamsize>(placeholder.size()));
    if (!output) throw std::runtime_error("Cannot reserve P6NX archive header");
    const auto payload_start = output.tellp();
    if (payload_start == std::streampos(-1))
        throw std::runtime_error("Cannot determine P6NX payload position");

    ArithmeticEncoder encoder(output);
    V13EncoderState models;
    Crc32State checksum;
    std::array<std::uint8_t, ChunkSize> buffer{};
    std::uint64_t original_size = 0u;
    for (;;) {
        input.read(reinterpret_cast<char*>(buffer.data()),
                   static_cast<std::streamsize>(buffer.size()));
        const auto count = input.gcount();
        if (count > 0) {
            const auto chunk_size = static_cast<std::size_t>(count);
            if (original_size > std::numeric_limits<std::uint64_t>::max() - chunk_size)
                throw std::length_error("Input is too large for the P6NX container");
            const auto chunk = std::span<const std::uint8_t>(buffer.data(), chunk_size);
            models.process(chunk, encoder);
            checksum.update(chunk);
            original_size += static_cast<std::uint64_t>(chunk_size);
            if (progress) progress(original_size, 0u);
        }
        if (input.eof()) break;
        if (!input) throw std::runtime_error("Failed while reading streaming input");
    }
    (void)encoder.finish();
    const auto payload_end = output.tellp();
    if (payload_end == std::streampos(-1) || payload_end < payload_start)
        throw std::runtime_error("Cannot determine P6NX payload size");
    const auto payload_size = static_cast<std::uint64_t>(payload_end - payload_start);
    const auto header = make_header(original_size, payload_size, checksum.finish());

    output.seekp(archive_start);
    output.write(reinterpret_cast<const char*>(header.data()),
                 static_cast<std::streamsize>(header.size()));
    output.seekp(payload_end);
    output.flush();
    if (!output) throw std::runtime_error("Failed while finalizing P6NX archive header");
}


void Archive::decompress(std::istream& input, std::ostream& output,
                         std::uint64_t max_output_size, ProgressCallback progress) {
    std::array<std::uint8_t, HeaderSize> header{};
    input.read(reinterpret_cast<char*>(header.data()),
               static_cast<std::streamsize>(header.size()));
    if (input.gcount() != static_cast<std::streamsize>(header.size()))
        throw std::runtime_error("Truncated P6NX archive header");
    for (std::size_t i = 0; i < Magic.size(); ++i)
        if (header[i] != Magic[i])
            throw std::runtime_error("Invalid P6NX archive signature");
    const auto header_span = std::span<const std::uint8_t>(header);
    const auto archive_version = read_u16(header_span, 4u);
    if (archive_version != LegacyFormatVersion && archive_version != 2u &&
        archive_version != PreviousFormatVersion && archive_version != 4u &&
        archive_version != 5u && archive_version != 6u &&
        archive_version != 7u && archive_version != 8u && archive_version != 9u && archive_version != 10u && archive_version != 11u && archive_version != 12u && archive_version != 13u && archive_version != 14u)
        throw std::runtime_error("Unsupported P6NX archive version");
    const auto original_size = read_u64(header_span, 8u);
    const auto payload_size = read_u64(header_span, 16u);
    const auto expected_crc = read_u32(header_span, 24u);
    if (archive_version == 14u) {
        const auto flags = read_u16(header_span, 6u);
        if ((flags & 0x001Fu) != 1u || (flags & 0xFFE0u) != 0u)
            throw std::runtime_error("Unsupported P6NX v14 codec flags");
        if (original_size > max_output_size ||
            payload_size > static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max()))
            throw std::length_error("P6NX v14 stream exceeds configured limits");
        std::vector<std::uint8_t> packed(static_cast<std::size_t>(payload_size));
        input.read(reinterpret_cast<char*>(packed.data()), static_cast<std::streamsize>(packed.size()));
        if (input.gcount() != static_cast<std::streamsize>(packed.size()))
            throw std::runtime_error("Truncated P6NX v14 LZMA2 payload");
        if (input.peek() != std::char_traits<char>::eof())
            throw std::runtime_error("P6NX archive contains trailing data");
        if (packed.empty()) throw std::runtime_error("Missing LZMA2 properties byte");
        const auto restored = lzma2::decode(packed[0],
            std::span<const std::uint8_t>(packed).subspan(1u), original_size, max_output_size);
        if (crc32(restored) != expected_crc)
            throw std::runtime_error("P6NX checksum mismatch: archive is damaged");
        output.write(reinterpret_cast<const char*>(restored.data()),
                     static_cast<std::streamsize>(restored.size()));
        output.flush();
        if (!output) throw std::runtime_error("Failed while writing extracted data");
        if (progress) progress(original_size, original_size);
        return;
    }
    if (read_u16(header_span, 6u) != 0u)
        throw std::runtime_error("Unsupported P6NX archive flags");
    if (original_size > max_output_size)
        throw std::length_error("P6NX output exceeds the configured size limit");

    ArithmeticDecoder decoder(input, payload_size);
    Crc32State checksum;
    std::array<std::uint8_t, 64u * 1024u> output_buffer{};
    std::size_t buffered = 0u;
    auto flush_output = [&]() {
        if (buffered == 0u) return;
        const auto chunk = std::span<const std::uint8_t>(output_buffer.data(), buffered);
        checksum.update(chunk);
        output.write(reinterpret_cast<const char*>(chunk.data()),
                     static_cast<std::streamsize>(chunk.size()));
        if (!output) throw std::runtime_error("Failed while writing extracted data");
        buffered = 0u;
    };
    std::uint64_t processed = 0u;
    auto emit = [&](std::uint8_t byte) {
        output_buffer[buffered++] = byte;
        ++processed;
        if (buffered == output_buffer.size()) flush_output();
        if (progress && (processed % output_buffer.size() == 0u || processed == original_size))
            progress(processed, original_size);
    };

    decode_payload(archive_version, original_size, decoder, emit);
    flush_output();
    if (!decoder.finish_input())
        throw std::runtime_error("Truncated P6NX payload");
    if (input.peek() != std::char_traits<char>::eof())
        throw std::runtime_error("P6NX archive contains trailing data");
    if (input.bad())
        throw std::runtime_error("Failed while reading P6NX payload");
    if (checksum.finish() != expected_crc)
        throw std::runtime_error("P6NX checksum mismatch: archive is damaged");
    output.flush();
    if (!output) throw std::runtime_error("Failed while flushing extracted data");
}

std::vector<std::uint8_t> Archive::decompress(
    std::span<const std::uint8_t> archive, std::uint64_t max_output_size) {
    if (archive.size() < HeaderSize)
        throw std::runtime_error("Truncated P6NX archive header");
    for (std::size_t i = 0; i < Magic.size(); ++i)
        if (archive[i] != Magic[i])
            throw std::runtime_error("Invalid P6NX archive signature");
    const auto archive_version = read_u16(archive, 4u);
    if (archive_version != LegacyFormatVersion && archive_version != 2u && archive_version != PreviousFormatVersion && archive_version != 4u && archive_version != 5u && archive_version != 6u &&
        archive_version != 7u && archive_version != 8u && archive_version != 9u && archive_version != 10u && archive_version != 11u && archive_version != 12u && archive_version != FormatVersion && archive_version != 14u)
        throw std::runtime_error("Unsupported P6NX archive version");
    if (archive_version != 14u && read_u16(archive, 6u) != 0u)
        throw std::runtime_error("Unsupported P6NX archive flags");

    const auto original_size = read_u64(archive, 8u);
    const auto payload_size = read_u64(archive, 16u);
    const auto expected_crc = read_u32(archive, 24u);
    if (archive_version == 14u) {
        const auto flags = read_u16(archive, 6u);
        if ((flags & 0x00FFu) != 1u || (flags & 0x00FEu) != 0u)
            throw std::runtime_error("Unsupported P6NX v14 codec flags");
        if (original_size > max_output_size ||
            original_size > static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max()))
            throw std::length_error("P6NX output exceeds the configured size limit");
        if (payload_size != static_cast<std::uint64_t>(archive.size() - HeaderSize))
            throw std::runtime_error("P6NX payload size mismatch");
        const auto payload = archive.subspan(HeaderSize);
        if (payload.empty()) throw std::runtime_error("Missing LZMA2 properties byte");
        const auto restored = lzma2::decode(payload[0], payload.subspan(1u), original_size, max_output_size);
        if (crc32(restored) != expected_crc)
            throw std::runtime_error("P6NX checksum mismatch: archive is damaged");
        return restored;
    }
    if (original_size > max_output_size ||
        original_size > static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max()))
        throw std::length_error("P6NX output exceeds the configured size limit");
    if (payload_size != static_cast<std::uint64_t>(archive.size() - HeaderSize))
        throw std::runtime_error("P6NX payload size mismatch");

    const auto payload = archive.subspan(HeaderSize);
    ArithmeticDecoder decoder{payload};
    std::vector<std::uint8_t> output;
    output.reserve(static_cast<std::size_t>(original_size));

    decode_payload(archive_version, original_size, decoder,
                   [&](std::uint8_t byte) { output.push_back(byte); });
    if (crc32(output) != expected_crc)
        throw std::runtime_error("P6NX checksum mismatch: archive is damaged");
    return output;
}


} // namespace paq6next
