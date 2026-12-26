#include "paq6next/archive.hpp"
#include "paq6next/adaptive_bit_model.hpp"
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
#include "paq6next/data_regime_mixer.hpp"
#include "paq6next/bit_position_mixer.hpp"
#include "paq6next/secondary_symbol_estimator.hpp"
#include "paq6next/numeric_field_model.hpp"
#include "paq6next/utf8_structure_model.hpp"
#include "paq6next/adaptive_predictor_router.hpp"
#include "paq6next/arithmetic_coder.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <sstream>
#include <vector>

namespace {
std::uint32_t crc32(const std::vector<std::uint8_t>& data) {
    std::uint32_t crc = 0xFFFFFFFFu;
    for (const auto byte : data) {
        crc ^= byte;
        for (unsigned i = 0; i < 8u; ++i)
            crc = (crc >> 1u) ^ ((crc & 1u) ? 0xEDB88320u : 0u);
    }
    return ~crc;
}

std::vector<std::uint8_t> make_v10_archive(const std::vector<std::uint8_t>& input) {
    paq6next::ArithmeticEncoder encoder;
    paq6next::AdaptiveBitModel global_model;
    paq6next::ByteContextModel context_model;
    paq6next::SecondOrderByteContextModel second_order_model;
    paq6next::RunLengthModel run_model;
    paq6next::LongRangeMatchModel long_match_model;
    paq6next::FourthOrderByteContextModel fourth_order_model;
    paq6next::WordContextModel word_model;
    paq6next::ByteDeltaModel delta_model;
    paq6next::TextStructureModel text_model;
    paq6next::MatchContinuationModel continuation_model;
    paq6next::SparseLongContextModel sparse_model;
    paq6next::MultiCandidateMatchModel multi_match_model;
    paq6next::BitPositionMixer<12> mixer;
    paq6next::SecondarySymbolEstimator sse;

    for (const auto byte : input) {
        for (unsigned bit_index = 0; bit_index < 8u; ++bit_index) {
            const bool bit = ((byte >> (7u - bit_index)) & 1u) != 0u;
            const std::array<std::uint16_t, 12> p{
                global_model.probability_zero(), context_model.probability_zero(),
                second_order_model.probability_zero(), run_model.probability_zero(),
                long_match_model.probability_zero(bit_index),
                fourth_order_model.probability_zero(bit_index),
                word_model.probability_zero(bit_index), delta_model.probability_zero(bit_index),
                text_model.probability_zero(bit_index), continuation_model.probability_zero(bit_index),
                sparse_model.probability_zero(bit_index), multi_match_model.probability_zero(bit_index)
            };
            const auto mixed = mixer.mix(p, bit_index);
            encoder.encode_bit(bit, sse.estimate(mixed, bit_index));
            sse.update(mixed, bit_index, bit);
            mixer.update(p, bit, mixed, bit_index);
            global_model.update(bit); context_model.update(bit);
            second_order_model.update(bit); run_model.update(bit);
            long_match_model.update(bit); fourth_order_model.update(bit);
            word_model.update(bit); delta_model.update(bit);
            text_model.update(bit); continuation_model.update(bit);
            sparse_model.update(bit); multi_match_model.update(bit);
        }
    }

    const auto payload = encoder.finish();
    std::vector<std::uint8_t> archive{'P','6','N','X',10u,0u,0u,0u};
    const auto append64 = [&](std::uint64_t value) {
        for (unsigned i = 0; i < 8u; ++i)
            archive.push_back(static_cast<std::uint8_t>(value >> (i * 8u)));
    };
    const auto append32 = [&](std::uint32_t value) {
        for (unsigned i = 0; i < 4u; ++i)
            archive.push_back(static_cast<std::uint8_t>(value >> (i * 8u)));
    };
    append64(input.size());
    append64(payload.size());
    append32(crc32(input));
    archive.insert(archive.end(), payload.begin(), payload.end());
    return archive;
}
std::vector<std::uint8_t> make_v11_archive(const std::vector<std::uint8_t>& input) {
    paq6next::ArithmeticEncoder encoder;
    paq6next::AdaptiveBitModel global_model;
    paq6next::ByteContextModel context_model;
    paq6next::SecondOrderByteContextModel second_order_model;
    paq6next::RunLengthModel run_model;
    paq6next::LongRangeMatchModel long_match_model;
    paq6next::FourthOrderByteContextModel fourth_order_model;
    paq6next::WordContextModel word_model;
    paq6next::ByteDeltaModel delta_model;
    paq6next::TextStructureModel text_model;
    paq6next::MatchContinuationModel continuation_model;
    paq6next::SparseLongContextModel sparse_model;
    paq6next::MultiCandidateMatchModel multi_match_model;
    paq6next::DataTypeModel data_model;
    paq6next::DataRegimeMixer<13> mixer;
    paq6next::SecondarySymbolEstimator sse;
    for (const auto byte : input) for (unsigned bit_index=0;bit_index<8u;++bit_index) {
        const bool bit=((byte>>(7u-bit_index))&1u)!=0u;
        const auto regime=data_model.regime();
        const std::array<std::uint16_t,13> p{global_model.probability_zero(),context_model.probability_zero(),second_order_model.probability_zero(),run_model.probability_zero(),long_match_model.probability_zero(bit_index),fourth_order_model.probability_zero(bit_index),word_model.probability_zero(bit_index),delta_model.probability_zero(bit_index),text_model.probability_zero(bit_index),continuation_model.probability_zero(bit_index),sparse_model.probability_zero(bit_index),multi_match_model.probability_zero(bit_index),data_model.probability_zero(bit_index)};
        const auto mixed=mixer.mix(p,regime,bit_index);
        encoder.encode_bit(bit,sse.estimate(mixed,bit_index)); sse.update(mixed,bit_index,bit); mixer.update(p,bit,mixed,regime,bit_index);
        global_model.update(bit); context_model.update(bit); second_order_model.update(bit); run_model.update(bit); long_match_model.update(bit); fourth_order_model.update(bit); word_model.update(bit); delta_model.update(bit); text_model.update(bit); continuation_model.update(bit); sparse_model.update(bit); multi_match_model.update(bit); data_model.update(bit);
    }
    const auto payload=encoder.finish();
    std::vector<std::uint8_t> archive{'P','6','N','X',11u,0u,0u,0u};
    const auto append64=[&](std::uint64_t value){for(unsigned i=0;i<8u;++i)archive.push_back(static_cast<std::uint8_t>(value>>(i*8u)));};
    const auto append32=[&](std::uint32_t value){for(unsigned i=0;i<4u;++i)archive.push_back(static_cast<std::uint8_t>(value>>(i*8u)));};
    append64(input.size()); append64(payload.size()); append32(crc32(input)); archive.insert(archive.end(),payload.begin(),payload.end());
    return archive;
}


std::vector<std::uint8_t> make_v12_archive(const std::vector<std::uint8_t>& input) {
    paq6next::ArithmeticEncoder encoder;
    paq6next::AdaptiveBitModel global_model;
    paq6next::ByteContextModel context_model;
    paq6next::SecondOrderByteContextModel second_order_model;
    paq6next::RunLengthModel run_model;
    paq6next::LongRangeMatchModel long_match_model;
    paq6next::FourthOrderByteContextModel fourth_order_model;
    paq6next::WordContextModel word_model;
    paq6next::ByteDeltaModel delta_model;
    paq6next::TextStructureModel text_model;
    paq6next::MatchContinuationModel continuation_model;
    paq6next::SparseLongContextModel sparse_model;
    paq6next::MultiCandidateMatchModel multi_match_model;
    paq6next::DataTypeModel data_model;
    paq6next::NumericFieldModel numeric_model;
    paq6next::Utf8StructureModel utf8_model;
    paq6next::AdaptivePredictorRouter<15, paq6next::DataTypeModel::RegimeCount> router;
    paq6next::DataRegimeMixer<15> mixer;
    paq6next::SecondarySymbolEstimator sse;
    for (const auto byte : input) for (unsigned bit_index=0;bit_index<8u;++bit_index) {
        const bool bit=((byte>>(7u-bit_index))&1u)!=0u;
        const auto regime=data_model.regime();
        const std::array<std::uint16_t,15> p{
            global_model.probability_zero(),context_model.probability_zero(),
            second_order_model.probability_zero(),run_model.probability_zero(),
            long_match_model.probability_zero(bit_index),fourth_order_model.probability_zero(bit_index),
            word_model.probability_zero(bit_index),delta_model.probability_zero(bit_index),
            text_model.probability_zero(bit_index),continuation_model.probability_zero(bit_index),
            sparse_model.probability_zero(bit_index),multi_match_model.probability_zero(bit_index),
            data_model.probability_zero(bit_index),numeric_model.probability_zero(bit_index),
            utf8_model.probability_zero(bit_index)};
        const auto routed=router.route(p,regime,bit_index);
        const auto mixed=mixer.mix(routed,regime,bit_index);
        encoder.encode_bit(bit,sse.estimate(mixed,bit_index));
        sse.update(mixed,bit_index,bit);
        mixer.update(routed,bit,mixed,regime,bit_index);
        router.update(p,bit,regime,bit_index);
        global_model.update(bit); context_model.update(bit); second_order_model.update(bit);
        run_model.update(bit); long_match_model.update(bit); fourth_order_model.update(bit);
        word_model.update(bit); delta_model.update(bit); text_model.update(bit);
        continuation_model.update(bit); sparse_model.update(bit); multi_match_model.update(bit);
        data_model.update(bit); numeric_model.update(bit); utf8_model.update(bit);
    }
    const auto payload=encoder.finish();
    std::vector<std::uint8_t> archive{'P','6','N','X',12u,0u,0u,0u};
    const auto append64=[&](std::uint64_t value){for(unsigned i=0;i<8u;++i)archive.push_back(static_cast<std::uint8_t>(value>>(i*8u)));};
    const auto append32=[&](std::uint32_t value){for(unsigned i=0;i<4u;++i)archive.push_back(static_cast<std::uint8_t>(value>>(i*8u)));};
    append64(input.size()); append64(payload.size()); append32(crc32(input));
    archive.insert(archive.end(),payload.begin(),payload.end());
    return archive;
}

}

int main() {
    std::vector<std::uint8_t> source;
    constexpr char pattern[] = "{\"id\":12345,\"name\":\"sample\",\"active\":true}\n";
    for (unsigned i = 0; i < 150u; ++i)
        for (const char c : pattern)
            if (c != '\0') source.push_back(static_cast<std::uint8_t>(c));

    const auto legacy_v10 = make_v10_archive(source);
    if (paq6next::Archive::decompress(legacy_v10) != source) {
        std::cerr << "P6NX v10 backward compatibility failed.\n";
        return 1;
    }

    const std::string legacy_bytes(reinterpret_cast<const char*>(legacy_v10.data()),
                                   legacy_v10.size());
    std::istringstream legacy_input(legacy_bytes, std::ios::in | std::ios::binary);
    std::ostringstream legacy_output(std::ios::out | std::ios::binary);
    paq6next::Archive::decompress(legacy_input, legacy_output);
    const auto streamed_legacy = legacy_output.str();
    const std::vector<std::uint8_t> streamed_restored(streamed_legacy.begin(), streamed_legacy.end());
    if (streamed_restored != source) {
        std::cerr << "Streaming P6NX v10 backward compatibility failed.\n";
        return 1;
    }

    const auto legacy_v11 = make_v11_archive(source);
    if (paq6next::Archive::decompress(legacy_v11) != source) {
        std::cerr << "P6NX v11 backward compatibility failed.\n";
        return 1;
    }

    const auto legacy_v12 = make_v12_archive(source);
    if (paq6next::Archive::decompress(legacy_v12) != source) {
        std::cerr << "P6NX v12 backward compatibility failed.\\n";
        return 1;
    }
    const std::string legacy_v12_bytes(reinterpret_cast<const char*>(legacy_v12.data()),
                                       legacy_v12.size());
    std::istringstream legacy_v12_input(legacy_v12_bytes, std::ios::in | std::ios::binary);
    std::ostringstream legacy_v12_output(std::ios::out | std::ios::binary);
    paq6next::Archive::decompress(legacy_v12_input, legacy_v12_output);
    if (legacy_v12_output.str() != std::string(source.begin(), source.end())) {
        std::cerr << "Streaming P6NX v12 backward compatibility failed.\\n";
        return 1;
    }

    const auto current = paq6next::Archive::compress(source);
    if (current.size() < 6u || current[4] != 13u || current[5] != 0u) {
        std::cerr << "New archives must use P6NX v13.\n";
        return 1;
    }
    if (paq6next::Archive::compress(source) != current) {\n        std::cerr << "P6NX v13 output is not deterministic.\\n";\n        return 1;\n    }\n    if (paq6next::Archive::decompress(current) != source) {
        std::cerr << "P6NX v13 round-trip failed.\n";
        return 1;
    }
    return 0;
}
