#ifndef FIXED_POINT_HPP
#define FIXED_POINT_HPP

#include <cstdint>

enum RoundingMode {
    TOWARD_ZERO = 0,
    TOWARD_NEAREST_EVEN = 1,
    TOWARD_POS_INFINITY = 2,
    TOWARD_NEG_INFINITY = 3
};

class FixedPoint {
public:
    FixedPoint(
        std::uint32_t A_bits,
        std::uint32_t B_bits,
        RoundingMode rounding_mode
    );

    void setValue(std::int64_t value);
    bool isZero() const;
    bool printValue() const;

    FixedPoint operator+(const FixedPoint& other) const;
    FixedPoint operator-(const FixedPoint& other) const;
    FixedPoint operator*(const FixedPoint& other) const;
    FixedPoint operator/(const FixedPoint& other) const;

private:
    std::int32_t value_ = 0;
    std::uint32_t A_bits_;
    std::uint32_t B_bits_;
    RoundingMode rounding_mode_;

    std::int64_t roundFraction(std::int64_t numerator, std::int64_t denominator) const;
};

#endif
