#pragma once
#include <cstdint>
#include <span>
#include <cstddef>
#include <vector>
namespace paq6next {
// p_zero is a fixed-point probability in [1, 65535] / 65536.
// Encoder and decoder must receive the same probability for every bit.
class ArithmeticEncoder final {
public:
    void reserve(std::size_t expected_payload_bytes) { bytes_.reserve(expected_payload_bytes); }
    void encode_bit(bool bit, std::uint16_t p_zero);
    [[nodiscard]] std::vector<std::uint8_t> finish();
private:
    void emit(bool bit);
    void emit_with_pending(bool bit);
    std::uint32_t low_{0}, high_{0xFFFFFFFFu}, pending_{0};
    std::vector<std::uint8_t> bytes_;
    std::uint8_t current_byte_{0};
    unsigned bits_in_byte_{0};
    bool finished_{false};
};
class ArithmeticDecoder final {
public:
    explicit ArithmeticDecoder(std::span<const std::uint8_t> input) noexcept;
    [[nodiscard]] bool decode_bit(std::uint16_t p_zero) noexcept;
private:
    [[nodiscard]] bool read_bit() noexcept;
    std::span<const std::uint8_t> input_;
    std::size_t bit_position_{0};
    std::uint32_t low_{0}, high_{0xFFFFFFFFu}, code_{0};
};
} // namespace paq6next
