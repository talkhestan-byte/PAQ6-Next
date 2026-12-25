#pragma once
#include <cstdint>
#include <span>
#include <cstddef>
#include <vector>
#include <istream>
#include <ostream>

namespace paq6next {
// p_zero is a fixed-point probability in [1, 65535] / 65536.
// Encoder and decoder must receive the same probability for every bit.
class ArithmeticEncoder final {
public:
    ArithmeticEncoder() = default;
    explicit ArithmeticEncoder(std::ostream& output) noexcept : output_(&output) {}
    void reserve(std::size_t expected_payload_bytes) { bytes_.reserve(expected_payload_bytes); }
    void encode_bit(bool bit, std::uint16_t p_zero);
    [[nodiscard]] std::vector<std::uint8_t> finish();
private:
    void emit(bool bit);
    void emit_byte(std::uint8_t byte);
    void emit_with_pending(bool bit);
    std::uint32_t low_{0}, high_{0xFFFFFFFFu}, pending_{0};
    std::vector<std::uint8_t> bytes_;
    std::ostream* output_{nullptr};
    std::uint8_t current_byte_{0};
    unsigned bits_in_byte_{0};
    bool finished_{false};
};

class ArithmeticDecoder final {
public:
    explicit ArithmeticDecoder(std::span<const std::uint8_t> input) noexcept;
    // Reads at most payload_size bytes; missing bytes are zero-padded for
    // arithmetic decoding but reported through input_valid().
    ArithmeticDecoder(std::istream& input, std::uint64_t payload_size) noexcept;
    [[nodiscard]] bool decode_bit(std::uint16_t p_zero) noexcept;
    [[nodiscard]] bool input_valid() const noexcept { return input_valid_; }
    [[nodiscard]] bool finish_input() noexcept;
private:
    [[nodiscard]] bool read_bit() noexcept;
    std::span<const std::uint8_t> input_;
    std::istream* stream_{nullptr};
    std::uint64_t stream_bytes_remaining_{0};
    std::uint8_t stream_byte_{0};
    unsigned stream_bits_remaining_{0};
    std::size_t bit_position_{0};
    std::uint32_t low_{0}, high_{0xFFFFFFFFu}, code_{0};
    bool input_valid_{true};
};
} // namespace paq6next
