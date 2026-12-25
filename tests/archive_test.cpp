#include "paq6next/archive.hpp"
#include "paq6next/adaptive_bit_model.hpp"
#include "paq6next/adaptive_probability_mixer.hpp"
#include "paq6next/arithmetic_coder.hpp"
#include "paq6next/byte_context_model.hpp"
#include "paq6next/run_length_model.hpp"
#include "paq6next/second_order_byte_context_model.hpp"
#include "paq6next/secondary_symbol_estimator.hpp"
#include "paq6next/logistic_gradient_mixer.hpp"
#include "paq6next/long_range_match_model.hpp"
#include "paq6next/fourth_order_byte_context_model.hpp"
#include "paq6next/word_context_model.hpp"
#include "paq6next/byte_delta_model.hpp"
#include "paq6next/text_structure_model.hpp"
#include "paq6next/match_continuation_model.hpp"
#include "paq6next/bit_position_mixer.hpp"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <random>
#include <span>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace {
bool round_trip(const std::vector<std::uint8_t>& input, const char* label) {
    const auto packed = paq6next::Archive::compress(input);
    const auto restored = paq6next::Archive::decompress(packed);
    if (restored != input) {
        std::cerr << "Archive round-trip failed: " << label << '\n';
        return false;
    }
    return true;
}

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
std::uint32_t test_crc32(const std::vector<std::uint8_t>& data) {
    std::uint32_t crc = 0xFFFFFFFFu;
    for (const auto byte : data) {
        crc ^= byte;
        for (unsigned bit = 0; bit < 8u; ++bit)
            crc = (crc >> 1u) ^ ((crc & 1u) ? 0xEDB88320u : 0u);
    }
    return ~crc;
}

std::vector<std::uint8_t> make_legacy_v1_archive(
    const std::vector<std::uint8_t>& input) {
    paq6next::ArithmeticEncoder encoder;
    paq6next::AdaptiveBitModel global_model;
    paq6next::ByteContextModel context_model;
    paq6next::AdaptiveProbabilityMixer mixer{128u, 1u};
    paq6next::RunLengthModel run_model;
    for (const auto byte : input) {
        for (int i = 7; i >= 0; --i) {
            const bool bit = ((byte >> i) & 1u) != 0u;
            const auto global_p = global_model.probability_zero();
            const auto byte_context_p = context_model.probability_zero();
            const auto run_p = run_model.probability_zero();
            const auto context_p = static_cast<std::uint16_t>(
                (static_cast<std::uint32_t>(byte_context_p) * 3u + run_p + 2u) / 4u);
            encoder.encode_bit(bit, mixer.mix(global_p, context_p));
            mixer.update(global_p, context_p, bit);
            global_model.update(bit);
            context_model.update(bit);
            run_model.update(bit);
        }
    }
    const auto payload = encoder.finish();
    std::vector<std::uint8_t> archive{'P', '6', 'N', 'X'};
    append_u16(archive, 1u);
    append_u16(archive, 0u);
    append_u64(archive, input.size());
    append_u64(archive, payload.size());
    append_u32(archive, test_crc32(input));
    archive.insert(archive.end(), payload.begin(), payload.end());
    return archive;
}

std::vector<std::uint8_t> make_legacy_v2_or_v3_archive(
    const std::vector<std::uint8_t>& input, std::uint16_t version) {
    paq6next::ArithmeticEncoder encoder;
    paq6next::AdaptiveBitModel global_model;
    paq6next::ByteContextModel context_model;
    paq6next::SecondOrderByteContextModel second_order_model;
    paq6next::AdaptiveProbabilityMixer order_mixer{128u, 1u};
    paq6next::AdaptiveProbabilityMixer mixer{128u, 1u};
    paq6next::RunLengthModel run_model;
    paq6next::SecondarySymbolEstimator sse;
    for (const auto byte : input) {
        for (unsigned bit_index = 0; bit_index < 8u; ++bit_index) {
            const bool bit = ((byte >> (7u - bit_index)) & 1u) != 0u;
            const auto global_p = global_model.probability_zero();
            const auto first_p = context_model.probability_zero();
            const auto second_p = second_order_model.probability_zero();
            const auto order_p = order_mixer.mix(first_p, second_p);
            const auto run_p = run_model.probability_zero();
            const auto context_p = static_cast<std::uint16_t>(
                (static_cast<std::uint32_t>(order_p) * 3u + run_p + 2u) / 4u);
            const auto mixed_p = mixer.mix(global_p, context_p);
            const auto probability = version == 3u
                ? sse.estimate(mixed_p, bit_index) : mixed_p;
            encoder.encode_bit(bit, probability);
            if (version == 3u) sse.update(mixed_p, bit_index, bit);
            mixer.update(global_p, context_p, bit);
            order_mixer.update(first_p, second_p, bit);
            global_model.update(bit);
            context_model.update(bit);
            second_order_model.update(bit);
            run_model.update(bit);
        }
    }
    const auto payload = encoder.finish();
    std::vector<std::uint8_t> archive{'P', '6', 'N', 'X'};
    append_u16(archive, version);
    append_u16(archive, 0u);
    append_u64(archive, input.size());
    append_u64(archive, payload.size());
    append_u32(archive, test_crc32(input));
    archive.insert(archive.end(), payload.begin(), payload.end());
    return archive;
}

std::vector<std::uint8_t> make_legacy_v4_archive(
    const std::vector<std::uint8_t>& input) {
    paq6next::ArithmeticEncoder encoder;
    paq6next::AdaptiveBitModel global_model;
    paq6next::ByteContextModel context_model;
    paq6next::SecondOrderByteContextModel second_order_model;
    paq6next::RunLengthModel run_model;
    paq6next::LogisticGradientMixer<4> mixer;
    paq6next::SecondarySymbolEstimator sse;
    for (const auto byte : input) {
        for (unsigned bit_index = 0; bit_index < 8u; ++bit_index) {
            const bool bit = ((byte >> (7u - bit_index)) & 1u) != 0u;
            const std::array<std::uint16_t, 4> predictions{
                global_model.probability_zero(), context_model.probability_zero(),
                second_order_model.probability_zero(), run_model.probability_zero()
            };
            const auto mixed_p = mixer.mix(predictions);
            encoder.encode_bit(bit, sse.estimate(mixed_p, bit_index));
            sse.update(mixed_p, bit_index, bit);
            mixer.update(predictions, bit);
            global_model.update(bit);
            context_model.update(bit);
            second_order_model.update(bit);
            run_model.update(bit);
        }
    }
    const auto payload = encoder.finish();
    std::vector<std::uint8_t> archive{'P', '6', 'N', 'X'};
    append_u16(archive, 4u);
    append_u16(archive, 0u);
    append_u64(archive, input.size());
    append_u64(archive, payload.size());
    append_u32(archive, test_crc32(input));
    archive.insert(archive.end(), payload.begin(), payload.end());
    return archive;
}

std::vector<std::uint8_t> make_legacy_v5_archive(
    const std::vector<std::uint8_t>& input) {
    paq6next::ArithmeticEncoder encoder;
    paq6next::AdaptiveBitModel global_model;
    paq6next::ByteContextModel context_model;
    paq6next::SecondOrderByteContextModel second_order_model;
    paq6next::RunLengthModel run_model;
    paq6next::LongRangeMatchModel match_model;
    paq6next::LogisticGradientMixer<5> mixer;
    paq6next::SecondarySymbolEstimator sse;
    for (const auto byte : input) {
        for (unsigned bit_index = 0; bit_index < 8u; ++bit_index) {
            const bool bit = ((byte >> (7u - bit_index)) & 1u) != 0u;
            const std::array<std::uint16_t, 5> predictions{
                global_model.probability_zero(), context_model.probability_zero(),
                second_order_model.probability_zero(), run_model.probability_zero(),
                match_model.probability_zero(bit_index)
            };
            const auto mixed_p = mixer.mix(predictions);
            encoder.encode_bit(bit, sse.estimate(mixed_p, bit_index));
            sse.update(mixed_p, bit_index, bit);
            mixer.update(predictions, bit);
            global_model.update(bit);
            context_model.update(bit);
            second_order_model.update(bit);
            run_model.update(bit);
            match_model.update(bit);
        }
    }
    const auto payload = encoder.finish();
    std::vector<std::uint8_t> archive{'P', '6', 'N', 'X'};
    append_u16(archive, 5u);
    append_u16(archive, 0u);
    append_u64(archive, input.size());
    append_u64(archive, payload.size());
    append_u32(archive, test_crc32(input));
    archive.insert(archive.end(), payload.begin(), payload.end());
    return archive;
}

std::vector<std::uint8_t> make_legacy_v6_archive(
    const std::vector<std::uint8_t>& input) {
    paq6next::ArithmeticEncoder encoder;
    paq6next::AdaptiveBitModel global_model;
    paq6next::ByteContextModel context_model;
    paq6next::SecondOrderByteContextModel second_order_model;
    paq6next::RunLengthModel run_model;
    paq6next::LongRangeMatchModel match_model;
    paq6next::FourthOrderByteContextModel fourth_order_model;
    paq6next::LogisticGradientMixer<6> mixer;
    paq6next::SecondarySymbolEstimator sse;
    for (const auto byte : input) {
        for (unsigned bit_index = 0; bit_index < 8u; ++bit_index) {
            const bool bit = ((byte >> (7u - bit_index)) & 1u) != 0u;
            const std::array<std::uint16_t, 6> predictions{
                global_model.probability_zero(), context_model.probability_zero(),
                second_order_model.probability_zero(), run_model.probability_zero(),
                match_model.probability_zero(bit_index),
                fourth_order_model.probability_zero(bit_index)
            };
            const auto mixed_p = mixer.mix(predictions);
            encoder.encode_bit(bit, sse.estimate(mixed_p, bit_index));
            sse.update(mixed_p, bit_index, bit);
            mixer.update(predictions, bit);
            global_model.update(bit);
            context_model.update(bit);
            second_order_model.update(bit);
            run_model.update(bit);
            match_model.update(bit);
            fourth_order_model.update(bit);
        }
    }
    const auto payload = encoder.finish();
    std::vector<std::uint8_t> archive{'P', '6', 'N', 'X'};
    append_u16(archive, 6u);
    append_u16(archive, 0u);
    append_u64(archive, input.size());
    append_u64(archive, payload.size());
    append_u32(archive, test_crc32(input));
    archive.insert(archive.end(), payload.begin(), payload.end());
    return archive;
}

std::vector<std::uint8_t> make_legacy_v7_archive(
    const std::vector<std::uint8_t>& input) {
    paq6next::ArithmeticEncoder encoder;
    paq6next::AdaptiveBitModel global_model;
    paq6next::ByteContextModel context_model;
    paq6next::SecondOrderByteContextModel second_order_model;
    paq6next::RunLengthModel run_model;
    paq6next::LongRangeMatchModel match_model;
    paq6next::FourthOrderByteContextModel fourth_order_model;
    paq6next::WordContextModel word_model;
    paq6next::LogisticGradientMixer<7> mixer;
    paq6next::SecondarySymbolEstimator sse;
    for (const auto byte : input) {
        for (unsigned bit_index = 0; bit_index < 8u; ++bit_index) {
            const bool bit = ((byte >> (7u - bit_index)) & 1u) != 0u;
            const std::array<std::uint16_t, 7> predictions{
                global_model.probability_zero(), context_model.probability_zero(),
                second_order_model.probability_zero(), run_model.probability_zero(),
                match_model.probability_zero(bit_index),
                fourth_order_model.probability_zero(bit_index),
                word_model.probability_zero(bit_index)
            };
            const auto mixed_p = mixer.mix(predictions);
            encoder.encode_bit(bit, sse.estimate(mixed_p, bit_index));
            sse.update(mixed_p, bit_index, bit);
            mixer.update(predictions, bit);
            global_model.update(bit);
            context_model.update(bit);
            second_order_model.update(bit);
            run_model.update(bit);
            match_model.update(bit);
            fourth_order_model.update(bit);
            word_model.update(bit);
        }
    }
    const auto payload = encoder.finish();
    std::vector<std::uint8_t> archive{'P', '6', 'N', 'X'};
    append_u16(archive, 7u);
    append_u16(archive, 0u);
    append_u64(archive, input.size());
    append_u64(archive, payload.size());
    append_u32(archive, test_crc32(input));
    archive.insert(archive.end(), payload.begin(), payload.end());
    return archive;
}

std::vector<std::uint8_t> make_legacy_v8_archive(const std::vector<std::uint8_t>& input) {
    paq6next::ArithmeticEncoder encoder;
    paq6next::AdaptiveBitModel global_model;
    paq6next::ByteContextModel context_model;
    paq6next::SecondOrderByteContextModel second_order_model;
    paq6next::RunLengthModel run_model;
    paq6next::LongRangeMatchModel match_model;
    paq6next::FourthOrderByteContextModel fourth_order_model;
    paq6next::WordContextModel word_model;
    paq6next::ByteDeltaModel delta_model;
    paq6next::LogisticGradientMixer<8> mixer;
    paq6next::SecondarySymbolEstimator sse;
    for (const auto byte : input) {
        for (unsigned bit_index = 0; bit_index < 8u; ++bit_index) {
            const bool bit = ((byte >> (7u - bit_index)) & 1u) != 0u;
            const std::array<std::uint16_t, 8> predictions{
                global_model.probability_zero(), context_model.probability_zero(),
                second_order_model.probability_zero(), run_model.probability_zero(),
                match_model.probability_zero(bit_index), fourth_order_model.probability_zero(bit_index),
                word_model.probability_zero(bit_index), delta_model.probability_zero(bit_index)
            };
            const auto mixed_p = mixer.mix(predictions);
            encoder.encode_bit(bit, sse.estimate(mixed_p, bit_index));
            sse.update(mixed_p, bit_index, bit);
            mixer.update(predictions, bit, mixed_p);
            global_model.update(bit); context_model.update(bit);
            second_order_model.update(bit); run_model.update(bit);
            match_model.update(bit); fourth_order_model.update(bit);
            word_model.update(bit); delta_model.update(bit);
        }
    }
    const auto payload = encoder.finish();
    std::vector<std::uint8_t> archive{'P', '6', 'N', 'X'};
    append_u16(archive, 8u); append_u16(archive, 0u);
    append_u64(archive, input.size()); append_u64(archive, payload.size());
    append_u32(archive, test_crc32(input));
    archive.insert(archive.end(), payload.begin(), payload.end());
    return archive;
}

std::vector<std::uint8_t> make_legacy_v9_archive(const std::vector<std::uint8_t>& input) {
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
    paq6next::BitPositionMixer<10> mixer;
    paq6next::SecondarySymbolEstimator sse;
    for (const auto byte : input) {
        for (unsigned bit_index = 0; bit_index < 8u; ++bit_index) {
            const bool bit = ((byte >> (7u - bit_index)) & 1u) != 0u;
            const std::array<std::uint16_t, 10> predictions{
                global_model.probability_zero(), context_model.probability_zero(),
                second_order_model.probability_zero(), run_model.probability_zero(),
                long_match_model.probability_zero(bit_index), fourth_order_model.probability_zero(bit_index),
                word_model.probability_zero(bit_index), delta_model.probability_zero(bit_index),
                text_model.probability_zero(bit_index), continuation_model.probability_zero(bit_index)
            };
            const auto mixed_p = mixer.mix(predictions, bit_index);
            encoder.encode_bit(bit, sse.estimate(mixed_p, bit_index));
            sse.update(mixed_p, bit_index, bit);
            mixer.update(predictions, bit, mixed_p, bit_index);
            global_model.update(bit); context_model.update(bit);
            second_order_model.update(bit); run_model.update(bit);
            long_match_model.update(bit); fourth_order_model.update(bit);
            word_model.update(bit); delta_model.update(bit);
            text_model.update(bit); continuation_model.update(bit);
        }
    }
    const auto payload = encoder.finish();
    std::vector<std::uint8_t> archive{'P', '6', 'N', 'X'};
    append_u16(archive, 9u); append_u16(archive, 0u);
    append_u64(archive, input.size()); append_u64(archive, payload.size());
    append_u32(archive, test_crc32(input));
    archive.insert(archive.end(), payload.begin(), payload.end());
    return archive;
}

bool stream_decode_matches(const std::vector<std::uint8_t>& archive,
                           const std::vector<std::uint8_t>& expected) {
    const std::string packed(reinterpret_cast<const char*>(archive.data()),archive.size());
    std::istringstream input(packed,std::ios::in|std::ios::binary);
    std::ostringstream output(std::ios::out|std::ios::binary);
    try { paq6next::Archive::decompress(input,output); }
    catch (const std::exception& error) {
        std::cerr<<"Streaming legacy decode failed: "<<error.what()<<'\n';
        return false;
    }
    const auto restored=output.str();
    return restored.size()==expected.size() &&
        std::equal(restored.begin(),restored.end(),expected.begin(),
                   [](char a,std::uint8_t b){return static_cast<std::uint8_t>(a)==b;});
}

template <typename F>
bool must_throw(F&& action, const char* label) {
    try { action(); }
    catch (const std::exception&) { return true; }
    std::cerr << "Expected archive rejection: " << label << '\n';
    return false;
}
}

int main() {
    if (!round_trip({}, "empty input")) return 1;

    std::vector<std::uint8_t> repeated(8192u, 0x41u);
    if (!round_trip(repeated, "repeated bytes")) return 1;

    std::vector<std::uint8_t> sequence(4096u);
    for (std::size_t i = 0; i < sequence.size(); ++i)
        sequence[i] = static_cast<std::uint8_t>(i & 0xFFu);
    if (!round_trip(sequence, "byte sequence")) return 1;

    std::vector<std::uint8_t> random_data(16384u);
    std::mt19937 rng(0x5041364Eu);
    for (auto& byte : random_data) byte = static_cast<std::uint8_t>(rng() & 0xFFu);
    if (!round_trip(random_data, "deterministic random data")) return 1;

    const auto legacy_archive = make_legacy_v1_archive(repeated);
    if (!stream_decode_matches(legacy_archive,repeated)) return 1;
    if (paq6next::Archive::decompress(legacy_archive) != repeated) {
        std::cerr << "Legacy P6NX v1 archive was not decoded correctly.\n";
        return 1;
    }

    for (const auto version : {2u, 3u}) {
        const auto legacy = make_legacy_v2_or_v3_archive(repeated, static_cast<std::uint16_t>(version));
    if (!stream_decode_matches(legacy,repeated)) return 1;
        if (paq6next::Archive::decompress(legacy) != repeated) {
            std::cerr << "Legacy P6NX v" << version << " archive was not decoded correctly.\n";
            return 1;
        }
    }

    const auto legacy_v4 = make_legacy_v4_archive(repeated);
    if (paq6next::Archive::decompress(legacy_v4) != repeated ||
        !stream_decode_matches(legacy_v4,repeated)) {
        std::cerr << "Legacy P6NX v4 archive was not decoded correctly.\n";
        return 1;
    }

    const auto legacy_v5 = make_legacy_v5_archive(repeated);
    if (!stream_decode_matches(legacy_v5,repeated)) return 1;
    if (paq6next::Archive::decompress(legacy_v5) != repeated) {
        std::cerr << "Legacy P6NX v5 archive was not decoded correctly.\n";
        return 1;
    }

    const auto legacy_v6 = make_legacy_v6_archive(repeated);
    if (!stream_decode_matches(legacy_v6,repeated)) return 1;
    if (paq6next::Archive::decompress(legacy_v6) != repeated) {
        std::cerr << "Legacy P6NX v6 archive was not decoded correctly.\n";
        return 1;
    }

    const auto legacy_v7 = make_legacy_v7_archive(repeated);
    if (!stream_decode_matches(legacy_v7,repeated)) return 1;
    if (paq6next::Archive::decompress(legacy_v7) != repeated) {
        std::cerr << "Legacy P6NX v7 archive was not decoded correctly.\n";
        return 1;
    }

    const auto legacy_v8 = make_legacy_v8_archive(repeated);
    if (!stream_decode_matches(legacy_v8,repeated) ||
        paq6next::Archive::decompress(legacy_v8) != repeated) {
        std::cerr << "Legacy P6NX v8 archive was not decoded correctly.\n";
        return 1;
    }

    const auto legacy_v9 = make_legacy_v9_archive(repeated);
    if (!stream_decode_matches(legacy_v9,repeated) ||
        paq6next::Archive::decompress(legacy_v9) != repeated) {
        std::cerr << "Legacy P6NX v9 archive was not decoded correctly.\\n";
        return 1;
    }

    auto packed = paq6next::Archive::compress(repeated);
    if (!stream_decode_matches(packed,repeated)) return 1;
    if (packed[4] != 11u || packed[5] != 0u) {
        std::cerr << "New archives must use P6NX format version 11.\n";
        return 1;
    }
    if (!must_throw([&] { (void)paq6next::Archive::decompress(
            std::span<const std::uint8_t>(packed.data(), packed.size()).first(10u)); },
            "truncated header")) return 1;

    auto bad_magic = packed;
    bad_magic[0] ^= 0xFFu;
    if (!must_throw([&] { (void)paq6next::Archive::decompress(bad_magic); },
                    "invalid signature")) return 1;

    auto bad_version = packed;
    bad_version[4] = 99u;
    if (!must_throw([&] { (void)paq6next::Archive::decompress(bad_version); },
                    "unsupported version")) return 1;

    auto bad_flags = packed;
    bad_flags[6] = 1u;
    if (!must_throw([&] { (void)paq6next::Archive::decompress(bad_flags); },
                    "unsupported flags")) return 1;

    if (!must_throw([&] { (void)paq6next::Archive::decompress(packed, 100u); },
                    "output limit")) return 1;

    auto damaged_checksum = packed;
    damaged_checksum[24] ^= 0x01u;
    if (!must_throw([&] { (void)paq6next::Archive::decompress(damaged_checksum); },
                    "checksum mismatch")) return 1;

    auto truncated_payload = packed;
    truncated_payload.pop_back();
    if (!must_throw([&] { (void)paq6next::Archive::decompress(truncated_payload); },
                    "truncated payload")) return 1;

    auto trailing_data = packed;
    trailing_data.push_back(0u);
    if (!must_throw([&] { (void)paq6next::Archive::decompress(trailing_data); },
                    "trailing payload data")) return 1;

    auto oversized = packed;
    for (unsigned i = 0; i < 8u; ++i) oversized[8u + i] = 0xFFu;
    if (!must_throw([&] { (void)paq6next::Archive::decompress(oversized, 1u << 20u); },
                    "hostile original size")) return 1;

    for (std::size_t sample = 0; sample < 64u; ++sample) {
        const auto offset = (sample * 7919u) % packed.size();
        const auto bit = static_cast<unsigned>(sample % 8u);
        auto mutated = packed;
        mutated[offset] ^= static_cast<std::uint8_t>(1u << bit);
        try {
            const auto decoded = paq6next::Archive::decompress(mutated, 1u << 20u);
            if (decoded != repeated) {
                std::cerr << "Mutation produced altered output at byte "
                          << offset << ", bit " << bit << '\n';
                return 1;
            }
        } catch (const std::exception&) {
        }
    }

    std::cout << "P6NX archive hardening tests passed.\n";
    return 0;
}
