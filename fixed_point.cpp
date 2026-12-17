#include "fixed_point.hpp"

#include <cinttypes>
#include <cstdint>
#include <cstdio>

FixedPoint::FixedPoint(std::uint32_t A_bits, std::uint32_t B_bits, RoundingMode rounding_mode)
{
    A_bits_ = A_bits;
    B_bits_ = B_bits;
    rounding_mode_ = rounding_mode;
}

void FixedPoint::setValue(std::int64_t value)
{
    const std::uint32_t width = A_bits_ + B_bits_;
    const std::uint64_t modulus = std::uint64_t{1} << width;
    const std::uint64_t mask = modulus - 1;

    // Оставляем младшие A+B бит
    const std::uint64_t bits = static_cast<std::uint64_t>(value) & mask;

    std::int64_t signed_value = static_cast<std::int64_t>(bits);

    // Превращаем в дополнении до двух
    if (bits >= modulus / 2) {
        signed_value -= static_cast<std::int64_t>(modulus);
    }

    value_ = static_cast<std::int32_t>(signed_value);
}

bool FixedPoint::isZero() const
{
    return value_ == 0;
}

std::int64_t FixedPoint::roundFraction(std::int64_t numerator, std::int64_t denominator) const
{
    std::int64_t rounded_value = numerator / denominator;
    std::int64_t remainder = numerator % denominator;

    // Округление вниз и неотрицательный остаток
    if (remainder < 0) {
        rounded_value -= 1;
        remainder += denominator;
    }

    if (remainder == 0) {
        return rounded_value;
    }

    switch (rounding_mode_) {
    case TOWARD_ZERO:
        if (numerator < 0) {
            rounded_value += 1;
        }
        break;

    case TOWARD_NEAREST_EVEN:
        if (remainder * 2 > denominator || (remainder * 2 == denominator && rounded_value % 2 != 0)) {
            rounded_value += 1;
        }
        break;

    case TOWARD_POS_INFINITY:
        rounded_value += 1;
        break;

    case TOWARD_NEG_INFINITY:
        break;
    }

    return rounded_value;
}

FixedPoint FixedPoint::operator+(const FixedPoint& other) const
{
    FixedPoint result(A_bits_, B_bits_, rounding_mode_);

    const std::int64_t sum = static_cast<std::int64_t>(value_) + other.value_;
    result.setValue(sum);

    return result;
}

FixedPoint FixedPoint::operator-(const FixedPoint& other) const
{
    FixedPoint result(A_bits_, B_bits_, rounding_mode_);

    const std::int64_t difference = static_cast<std::int64_t>(value_) - other.value_;
    result.setValue(difference);

    return result;
}

FixedPoint FixedPoint::operator*(const FixedPoint& other) const
{
    FixedPoint result(A_bits_, B_bits_, rounding_mode_);

    const std::int64_t multiplication_result = static_cast<std::int64_t>(value_) * other.value_;
    const std::int64_t fractional_divisor = std::int64_t{1} << B_bits_;
    const std::int64_t rounded_value = roundFraction(multiplication_result, fractional_divisor);

    // Ограничиваем разрядность и записываем в дополнении до двух
    result.setValue(rounded_value);

    return result;
}

FixedPoint FixedPoint::operator/(const FixedPoint& other) const
{
    FixedPoint result(A_bits_, B_bits_, rounding_mode_);

    const std::int64_t fractional_divisor = std::int64_t{1} << B_bits_;
    std::int64_t division_numerator = static_cast<std::int64_t>(value_) * fractional_divisor;
    std::int64_t division_denominator = other.value_;

    // Переносим знак знаменателя в числитель
    if (division_denominator < 0) {
        division_numerator = -division_numerator;
        division_denominator = -division_denominator;
    }

    const std::int64_t rounded_value = roundFraction(division_numerator, division_denominator);

    result.setValue(rounded_value);

    return result;
}

bool FixedPoint::printValue() const
{
    const std::int64_t fractional_divisor = std::int64_t{1} << B_bits_;
    const std::int64_t decimal_numerator = static_cast<std::int64_t>(value_) * 1000;

    // Округление до целого количества тысячных
    const std::int64_t rounded_value = roundFraction(decimal_numerator, fractional_divisor);

    // Определяем знак, чтобы не вывести -0.000
    const bool negative = rounded_value < 0;

    const std::uint64_t magnitude = static_cast<std::uint64_t>(negative ? -rounded_value : rounded_value);

    int length = std::printf("%s%" PRIu64 ".%03" PRIu64 "\n", negative ? "-" : "", magnitude / 1000, magnitude % 1000);


    if (length < 0) {
        return false;
    }

    return std::fflush(stdout) == 0;
}
