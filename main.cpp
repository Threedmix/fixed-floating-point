#include "fixed_point.hpp"
#include "floating_point.hpp"

#include <charconv>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <string>
#include <system_error>

bool parseUnsigned(const std::string& text, int base, std::uint32_t& value)
{
    if (text.empty()) {
        return false;
    }

    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value, base);

    return parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size();
}

bool parseHex(const std::string& text, std::uint32_t& value)
{
    if (text.size() < 3 || text[0] != '0' || (text[1] != 'x' && text[1] != 'X')) {
        return false;
    }

    return parseUnsigned(text.substr(2), 16, value);
}

int main(int argc, char* argv[])
{
    if (argc != 4 && argc != 6 && argc != 7) {
        std::fprintf(stderr, "Invalid number of arguments\n");
        return 1; 
    }

    const std::string format = argv[1];
    const bool floating = format == "h" || format == "s";

    std::uint32_t A_bits = 0;
    std::uint32_t B_bits = 0;

    if (!floating) {
        if (argc == 7) {
            std::fprintf(stderr, "Three operands are supported only for h and s formats\n");
            return 1;
        }

        const auto dot = format.find('.');
        if (dot == std::string::npos ||
            !parseUnsigned(format.substr(0, dot), 10, A_bits) ||
            !parseUnsigned(format.substr(dot + 1), 10, B_bits) ||
            A_bits < 1 || A_bits > 32 || B_bits > 32 - A_bits) {
            std::fprintf(stderr, "Invalid format: expected A.B, h or s\n");
            return 1;
        }
    }

    std::uint32_t rounding = 0;
    if (!parseUnsigned(argv[2], 10, rounding) || rounding > 3) {
        std::fprintf(stderr, "Invalid rounding mode\n");
        return 1;
    }

    std::string operation;
    int first_index = 3;

    if (argc == 6) {
        operation = argv[3];
        if (operation != "+" && operation != "-" && operation != "*" && operation != "/") {
            std::fprintf(stderr, "Invalid operation: expected +, -, *, /\n");
            return 1;
        }
        first_index = 4;
    } else if (argc == 7) {
        operation = argv[3];
        if (operation != "mad" && operation != "fma") {
            std::fprintf(stderr, "Invalid operation: expected mad or fma.\n");
            return 1;
        }
        first_index = 4;
    }

    std::uint32_t first_bits = 0;
    std::uint32_t second_bits = 0;
    std::uint32_t third_bits = 0;

    if (!parseHex(argv[first_index], first_bits)) {
        std::fprintf(stderr, "Invalid first number\n");
        return 1;
    }
    if (argc >= 6 && !parseHex(argv[5], second_bits)) {
        std::fprintf(stderr, "Invalid second number\n");
        return 1;
    }
    if (argc == 7 && !parseHex(argv[6], third_bits)) {
        std::fprintf(stderr, "Invalid third number\n");
        return 1;
    }

    if (floating) {
        FloatingPoint first(format[0], rounding);
        FloatingPoint second(format[0], rounding);
        FloatingPoint third(format[0], rounding);

        first.setValue(first_bits);
        second.setValue(second_bits);
        third.setValue(third_bits);

        FloatingPoint result = first;
        if (operation == "+") {
            result = first + second;
        } else if (operation == "-") {
            result = first - second;
        } else if (operation == "*") {
            result = first * second;
        } else if (operation == "/") {
            result = first / second;
        } else if (operation == "mad") {
            result = (first * second) + third;
        } else if (operation == "fma") {
            result = first.fma(second, third);
        }

        if (!result.printValue()) {
            std::fprintf(stderr, "Unable to write the result to stdout.\n");
            return 1;
        }
        return 0;
    }

    const RoundingMode rounding_mode = static_cast<RoundingMode>(rounding);
    FixedPoint first(A_bits, B_bits, rounding_mode);
    FixedPoint second(A_bits, B_bits, rounding_mode);
    first.setValue(first_bits);
    second.setValue(second_bits);

    if (operation == "/" && second.isZero()) {
        std::cout << "div_by_zero" << std::endl;
        if (!std::cout) {
            std::fprintf(stderr, "Unable to write the result to stdout.\n");
            return 1;
        }
        return 0;
    }

    FixedPoint result = first;
    if (operation == "+") {
        result = first + second;
    } else if (operation == "-") {
        result = first - second;
    } else if (operation == "*") {
        result = first * second;
    } else if (operation == "/") {
        result = first / second;
    }

    if (!result.printValue()) {
        std::fprintf(stderr, "Unable to format or write the result to stdout.\n");
        return 1;
    }
    return 0;
}
