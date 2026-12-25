#include "paq6next/archive.hpp"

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

#include <array>
#include <limits>
#include <stdexcept>

namespace paq6next {
namespace {
constexpr std::array<std::uint8_t, 4> Magic{'P', '6', 'N', 'X'};
constexpr std::uint16_t LegacyFormatVersion = 1u;
constexpr std::uint16_t PreviousFormatVersion = 3u;
constexpr std::uint16_t SseFormatVersion = 3u;
constexpr std::uint16_t FormatVersion = 7u;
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

std::uint32_t crc32(std::span<const std::uint8_t> data) noexcept {
    std::uint32_t crc = 0xFFFFFFFFu;
    for (const auto byte : data)
        crc = (crc >> 8u) ^ Crc32Table[(crc ^ byte) & 0xFFu];
    return ~crc;
}
void encode_payload(std::span<const std::uint8_t> input, ArithmeticEncoder& encoder) {
    AdaptiveBitModel global_model;
    ByteContextModel context_model;
    SecondOrderByteContextModel second_order_model;
    RunLengthModel run_model;
    LogisticGradientMixer<7> mixer;
    LongRangeMatchModel match_model;
    FourthOrderByteContextModel fourth_order_model;
    WordContextModel word_model;
    SecondarySymbolEstimator sse;
    for (const auto byte : input) {
        for (int i = 7; i >= 0; --i) {
            const bool bit = ((byte >> i) & 1u) != 0u;
            const std::array<std::uint16_t, 7> predictions{
                global_model.probability_zero(),
                context_model.probability_zero(),
                second_order_model.probability_zero(),
                run_model.probability_zero(),
                match_model.probability_zero(static_cast<unsigned>(7 - i)),
                fourth_order_model.probability_zero(static_cast<unsigned>(7 - i)),
                word_model.probability_zero(static_cast<unsigned>(7 - i))
            };
            const auto mixed_p = mixer.mix(predictions);
            const auto context = static_cast<std::size_t>(7 - i);
            const auto final_p = sse.estimate(mixed_p, context);
            encoder.encode_bit(bit, final_p);
            sse.update(mixed_p, context, bit);
            mixer.update(predictions, bit, mixed_p);
            global_model.update(bit);
            context_model.update(bit);
            second_order_model.update(bit);
            run_model.update(bit);
            match_model.update(bit);
            fourth_order_model.update(bit);
            word_model.update(bit);
        }
    }
}
} // namespace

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

std::vector<std::uint8_t> Archive::decompress(
    std::span<const std::uint8_t> archive, std::uint64_t max_output_size) {
    if (archive.size() < HeaderSize)
        throw std::runtime_error("Truncated P6NX archive header");
    for (std::size_t i = 0; i < Magic.size(); ++i)
        if (archive[i] != Magic[i])
            throw std::runtime_error("Invalid P6NX archive signature");
    const auto archive_version = read_u16(archive, 4u);
    if (archive_version != LegacyFormatVersion && archive_version != 2u && archive_version != PreviousFormatVersion && archive_version != 4u && archive_version != 5u && archive_version != 6u && archive_version != FormatVersion)
        throw std::runtime_error("Unsupported P6NX archive version");
    if (read_u16(archive, 6u) != 0u)
        throw std::runtime_error("Unsupported P6NX archive flags");

    const auto original_size = read_u64(archive, 8u);
    const auto payload_size = read_u64(archive, 16u);
    const auto expected_crc = read_u32(archive, 24u);
    if (original_size > max_output_size ||
        original_size > static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max()))
        throw std::length_error("P6NX output exceeds the configured size limit");
    if (payload_size != static_cast<std::uint64_t>(archive.size() - HeaderSize))
        throw std::runtime_error("P6NX payload size mismatch");

    const auto payload = archive.subspan(HeaderSize);
    ArithmeticDecoder decoder{payload};
    std::vector<std::uint8_t> output;
    output.reserve(static_cast<std::size_t>(original_size));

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
            output.push_back(byte);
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
            output.push_back(byte);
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
            output.push_back(byte);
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
            output.push_back(byte);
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
            output.push_back(byte);
        }
    } else {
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
            output.push_back(byte);
        }
    }
    if (crc32(output) != expected_crc)
        throw std::runtime_error("P6NX checksum mismatch: archive is damaged");
    return output;
}

} // namespace paq6next
