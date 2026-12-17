#include "floating_point.hpp"

#include <algorithm>
#include <cinttypes>
#include <cstdint>
#include <cstdio>
#include <string>

struct Format {
    int mantissa_bits;
    int exponent_bits;
    int bias;

    std::uint32_t hiddenBit() const
    {
        return std::uint32_t{1} << mantissa_bits;
    }

    std::uint32_t signMask() const
    {
        return std::uint32_t{1} << (mantissa_bits + exponent_bits);
    }

    std::uint32_t infinity() const
    {
        return ((std::uint32_t{1} << exponent_bits) - 1) << mantissa_bits;
    }
};

Format getFormat(char format)
{
    if (format == 'h') {
        return {10, 5, 15};
    }
    return {23, 8, 127};
}

struct Parts {
    bool negative;
    bool nan;
    bool infinity;
    std::uint32_t significand; // N: целая значащая часть
    int exponent; // q: показатель в F=(-1)^s * N * 2^q

    bool isZero() const
    {
        return !nan && !infinity && significand == 0;
    }
};

Parts decode(std::uint32_t bits, const Format& format)
{
    const std::uint32_t mantissa = bits & (format.hiddenBit() - 1);
    const std::uint32_t exponent = (bits & format.infinity()) >> format.mantissa_bits;
    const bool special = exponent == (std::uint32_t{1} << format.exponent_bits) - 1;  // Бесконечность или Nan

    return {
        (bits & format.signMask()) != 0,
        special && mantissa != 0,
        special && mantissa == 0,
        mantissa | ((exponent == 0 || special) ? 0 : format.hiddenBit()), // N = M + 2^n
        (exponent == 0 ? 1 : static_cast<int>(exponent)) - format.bias - format.mantissa_bits
    };
}

std::uint32_t signedBits(bool negative, std::uint32_t bits, const Format& format)
{
    return bits | (negative ? format.signMask() : 0);
}

std::uint32_t quietNaN(std::uint32_t bits, const Format& format)
{
    return bits | (format.hiddenBit() >> 1);
}

std::uint32_t invalidResult(const Format& format)
{
    // NaN из операции над не-NaN значениями
    return format.signMask() | format.infinity() | (format.hiddenBit() >> 1);
}

bool roundUp(bool negative, std::uint32_t mode, std::uint32_t retained, bool inexact, int half_comparison)
{
    // Ненулевые биты не отбрасывались, результат точный
    if (!inexact) {
        return false;
    }

    switch (mode) {
    case 1:
        return half_comparison > 0 || (half_comparison == 0 && (retained & 1) != 0);
    case 2:
        return !negative;
    case 3:
        return negative;
    default:
        return false;
    }
}

std::uint32_t overflow(bool negative, const Format& format, std::uint32_t mode)
{
    const bool to_infinity = mode == 1 || (mode == 2 && !negative) || (mode == 3 && negative);
    // Выбираем бесконечность или максимальное конечное число
    return signedBits(negative, format.infinity() - (to_infinity ? 0 : 1), format);
}

int highestBit(std::uint64_t value)
{
    int position = -1;
    while (value != 0) {
        value >>= 1;
        ++position;
    }
    return position;
}

std::uint64_t shiftSignificand(std::uint64_t value, int shift)
{
    if (shift >= 0) {
        return value << shift;
    }
    const int count = -shift;
    if (count >= 64) {
        return value != 0;
    }
    const std::uint64_t mask = (std::uint64_t{1} << count) - 1;
    // Если отброшенная часть не нулевая, то младший бит делаем не нулевым.
    return (value >> count) | ((value & mask) != 0);
}

std::uint32_t encodeResult(bool negative, std::uint64_t value, int exponent, const Format& format, std::uint32_t mode)
{
    if (value == 0) {
        return signedBits(negative, 0, format);
    }
    int result_exponent = std::max(exponent + highestBit(value), 1 - format.bias) - format.mantissa_bits;
    // Два дополнительных бита для округления
    const std::uint64_t extended = shiftSignificand(value, exponent - result_exponent + 2);
    std::uint32_t retained = static_cast<std::uint32_t>(extended >> 2);
    const int tail = static_cast<int>(extended & 3);
    if (roundUp(negative, mode, retained, tail != 0, tail < 2 ? -1 : (tail > 2 ? 1 : 0))) {
        ++retained;
    }
    if (retained == format.hiddenBit() * 2) {
        retained >>= 1;
        ++result_exponent;
    }
    if (result_exponent + format.mantissa_bits > format.bias) {
        return overflow(negative, format, mode);
    }
    const std::uint32_t field = retained < format.hiddenBit() ? 0 : static_cast<std::uint32_t>(result_exponent + format.mantissa_bits + format.bias);
    return signedBits(negative, (field << format.mantissa_bits) | (retained & (format.hiddenBit() - 1)), format);
}

std::uint32_t addValues(std::uint64_t first, int first_exponent, bool first_negative, std::uint64_t second, int second_exponent, bool second_negative, const Format& format, std::uint32_t mode)
{
    if (first == 0 && second == 0) {
        return signedBits(first_negative == second_negative ? first_negative : mode == 3, 0, format);
    }
    if (first == 0) {
        return encodeResult(second_negative, second, second_exponent, format, mode);
    }
    if (second == 0) {
        return encodeResult(first_negative, first, first_exponent, format, mode);
    }
    // Старший бит в позиции 61,при сложении может быть перенос в позицию 62, знак в позиции 63.
    const int common = std::max(first_exponent + highestBit(first), second_exponent + highestBit(second)) - 61;
    const auto left = static_cast<std::int64_t>(shiftSignificand(first, first_exponent - common));
    const auto right = static_cast<std::int64_t>(shiftSignificand(second, second_exponent - common));
    const std::int64_t sum = (first_negative ? -left : left) + (second_negative ? -right : right);
    const bool negative = sum == 0 ? mode == 3 : sum < 0;
    return encodeResult(negative, static_cast<std::uint64_t>(sum < 0 ? -sum : sum), common, format, mode);
}

std::uint32_t calculate(const std::string& operation, std::uint32_t first, std::uint32_t second, std::uint32_t third, const Format& format, std::uint32_t mode)
{
    Parts left = decode(first, format);
    Parts right = decode(second, format);
    const Parts addend = decode(third, format);
    if (left.nan) {
        return quietNaN(first, format);
    }
    if (right.nan) {
        return quietNaN(second, format);
    }
    if (operation == "fma" && addend.nan) {
        return quietNaN(third, format);
    }
    if (operation == "+" || operation == "-") {
        // Вычитание выполняем как сложение с противоположным знаком
        right.negative = right.negative != (operation == "-");
        if (left.infinity && right.infinity && left.negative != right.negative) {
            return invalidResult(format);
        }
        if (left.infinity || right.infinity) {
            return signedBits(left.infinity ? left.negative : right.negative, format.infinity(), format);
        }
        return addValues(left.significand, left.exponent, left.negative, right.significand, right.exponent, right.negative, format, mode);
    }

    const bool negative = left.negative != right.negative;
    if (operation == "/") {
        if ((left.infinity && right.infinity) || (left.isZero() && right.isZero())) {
            return invalidResult(format);
        }
        if (left.infinity || right.isZero()) {
            return signedBits(negative, format.infinity(), format);
        }
        if (right.infinity || left.isZero()) {
            return signedBits(negative, 0, format);
        }
        while (left.significand < format.hiddenBit()) {
            left.significand <<= 1;
            --left.exponent;
        }
        while (right.significand < format.hiddenBit()) {
            right.significand <<= 1;
            --right.exponent;
        }
        // 24 значащих бита single и 2 дополнительных бита для округления
        const std::uint64_t numerator = static_cast<std::uint64_t>(left.significand) << 26;
        const std::uint64_t quotient = (numerator / right.significand) | (numerator % right.significand != 0);
        return encodeResult(negative, quotient, left.exponent - right.exponent - 26, format, mode);
    }

    if ((left.infinity && right.isZero()) || (right.infinity && left.isZero())) {
        return invalidResult(format);
    }
    if (left.infinity || right.infinity) {
        if (operation == "fma" && addend.infinity && addend.negative != negative) {
            return invalidResult(format);
        }
        return signedBits(negative, format.infinity(), format);
    }
    if (operation == "fma" && addend.infinity) {
        return third;
    }
    const std::uint64_t product = static_cast<std::uint64_t>(left.significand) * right.significand;
    const int exponent = left.exponent + right.exponent;
    if (operation == "fma") {
        return addValues(product, exponent, negative, addend.significand, addend.exponent, addend.negative, format, mode);
    }
    return encodeResult(negative, product, exponent, format, mode);
}

FloatingPoint::FloatingPoint(char format, std::uint32_t rounding_mode)
{
    format_ = format;
    rounding_mode_ = rounding_mode;
}

void FloatingPoint::setValue(std::uint32_t bits)
{
    bits_ = format_ == 'h' ? bits & 0xFFFF : bits;
}

FloatingPoint FloatingPoint::operator+(const FloatingPoint& other) const
{
    FloatingPoint result = *this;
    result.setValue(calculate("+", bits_, other.bits_, 0, getFormat(format_), rounding_mode_));
    return result;
}

FloatingPoint FloatingPoint::operator-(const FloatingPoint& other) const
{
    FloatingPoint result = *this;
    result.setValue(calculate("-", bits_, other.bits_, 0, getFormat(format_), rounding_mode_));
    return result;
}

FloatingPoint FloatingPoint::operator*(const FloatingPoint& other) const
{
    FloatingPoint result = *this;
    result.setValue(calculate("*", bits_, other.bits_, 0, getFormat(format_), rounding_mode_));
    return result;
}

FloatingPoint FloatingPoint::operator/(const FloatingPoint& other) const
{
    FloatingPoint result = *this;
    result.setValue(calculate("/", bits_, other.bits_, 0, getFormat(format_), rounding_mode_));
    return result;
}

FloatingPoint FloatingPoint::fma(
    const FloatingPoint& second,
    const FloatingPoint& third
) const
{
    FloatingPoint result = *this;
    result.setValue(calculate("fma", bits_, second.bits_, third.bits_,
                                      getFormat(format_), rounding_mode_));
    return result;
}

bool FloatingPoint::printValue() const
{
    const Format format = getFormat(format_);
    const int print_width = (1 + format.exponent_bits + format.mantissa_bits) / 4;
    Parts parts = decode(bits_, format);
    const char* sign = parts.negative ? "-" : "";
    int length = 0;

    if (parts.nan) {
        length = std::printf("nan 0x%0*" PRIX32 "\n", print_width, bits_);
    } else if (parts.infinity) {
        length = std::printf("%sinf 0x%0*" PRIX32 "\n", sign, print_width, bits_);
    } else {
        int exponent = 0;
        std::uint32_t leading = 0;
        std::uint32_t mantissa = 0;
        const int digits = (format.mantissa_bits + 3) / 4;

        if (!parts.isZero()) {
            leading = 1;
            exponent = parts.exponent + format.mantissa_bits;
            while (parts.significand < format.hiddenBit()) {
                parts.significand <<= 1;
                --exponent;
            }
            mantissa = (parts.significand & (format.hiddenBit() - 1)) << (digits * 4 - format.mantissa_bits);
        }

        length = std::printf("%s0x%" PRIx32 ".%0*" PRIx32 "p%+d 0x%0*" PRIX32 "\n", sign, leading, digits, mantissa, exponent, print_width, bits_);
    }

    return length >= 0 && std::fflush(stdout) == 0;
}
