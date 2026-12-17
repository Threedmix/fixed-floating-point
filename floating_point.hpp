#ifndef LAB1_FLOATING_POINT_HPP
#define LAB1_FLOATING_POINT_HPP

#include <cstdint>

class FloatingPoint {
public:
    FloatingPoint(
        char format,
        std::uint32_t rounding_mode
    );

    void setValue(std::uint32_t bits);
    bool printValue() const;

    FloatingPoint operator+(const FloatingPoint& other) const;
    FloatingPoint operator-(const FloatingPoint& other) const;
    FloatingPoint operator*(const FloatingPoint& other) const;
    FloatingPoint operator/(const FloatingPoint& other) const;
    FloatingPoint fma( const FloatingPoint& second, const FloatingPoint& third) const;

private:
    char format_;
    std::uint32_t rounding_mode_;
    std::uint32_t bits_ = 0;

    FloatingPoint withBits(std::uint32_t bits) const;
};

#endif
