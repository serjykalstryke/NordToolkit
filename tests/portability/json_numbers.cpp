// SPDX-License-Identifier: BSD-3-Clause

#include "base/json.h"
#include "base/number_conversion.h"

#include <clocale>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

using nord::base::json::Value;

static void check(bool result, const char* name)
{
    if (!result)
        throw std::runtime_error(name);

    std::cout << "PASS: " << name << std::endl;
}

static double number(const char* text)
{
    const auto parsed = Value::parse(text);

    if (!parsed || !parsed->isNumber())
        throw std::runtime_error(text);

    return parsed->toDouble();
}

int main()
{
    using nord::base::detail::parseDouble;

    double parsed = 0;

    check(parseDouble("12.5", parsed) == std::errc()
          && parsed == 12.5,
          "Shared decimal conversion");

    for (const char* invalid :
         {"", "+1", " 1", "1 ", "0x1p1",
          "-0X1P1", "1,5", "1.2junk", "1e"}) {

        parsed = 42;

        check(parseDouble(invalid, parsed)
                  == std::errc::invalid_argument
              && parsed == 42,
              "Invalid conversion preserves destination");
    }

    check(parseDouble("1e4000", parsed)
              == std::errc::result_out_of_range,
          "Shared overflow detection");

    check(parseDouble("1e-4000", parsed)
              == std::errc::result_out_of_range,
          "Shared underflow detection");

    check(parseDouble("5e-324", parsed) == std::errc()
          && parsed ==
             std::numeric_limits<double>::denorm_min(),
          "Shared subnormal conversion");

    check(parseDouble("inf", parsed) == std::errc()
          && std::isinf(parsed),
          "Infinity conversion");

    check(parseDouble("nan", parsed) == std::errc()
          && std::isnan(parsed),
          "NaN conversion");

    check(number("123") == 123,
          "Integer parsing");

    check(number("-1234.5") == -1234.5,
          "Fractional parsing");

    check(number("1.25e2") == 125,
          "Scientific notation");

    check(number("1.25E-2") == 0.0125,
          "Negative exponent");

    check(std::signbit(number("-0.0")),
          "Negative zero preserved");

    check(number("5e-324") ==
          std::numeric_limits<double>::denorm_min(),
          "Subnormal number parsing");

    check(std::isinf(number("1e4000")),
          "Overflow handling");

    check(number("1e-4000") == 0.0,
          "Underflow handling");

    check(std::signbit(number("-1e-4000")),
          "Signed underflow");

    for (const char* invalid :
         {"01", "+1", "1.", ".5", "1e",
          "NaN", "Infinity", "0x10", "1,5"}) {

        check(!Value::parse(invalid),
              "Invalid JSON number rejected");
    }

    for (double original :
         {1.2345678901234567, -0.125, 1.0e100,
          std::numeric_limits<double>::denorm_min(),
          std::numeric_limits<double>::max()}) {

        const auto encoded = Value(original).serialize();
        const auto decoded = Value::parse(encoded);

        check(decoded && decoded->toDouble() == original,
              "Floating-point serialization round-trip");
    }

    // Confirm that JSON ignores the active decimal locale.
    if (std::setlocale(LC_NUMERIC, "de_DE.UTF-8")) {
        check(number("12.5") == 12.5,
              "Locale-independent JSON parsing");

        check(!Value::parse("12,5"),
              "Regional decimal separator rejected");

        const auto encoded = Value(12.5).serialize();

        check(encoded == "12.5",
              "Locale-independent JSON serialization");
    } else {
        std::cout << "SKIP: German locale unavailable\n";
    }

    std::setlocale(LC_NUMERIC, "C");

    std::cout << "ALL JSON NUMBER TESTS PASSED\n";
}
