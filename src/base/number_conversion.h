// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <fast_float/fast_float.h>
#include <string_view>
#include <system_error>

namespace nord::base::detail {

// Parses a complete floating-point token independently
// of the operating system and active regional locale.
//
// Leaves the destination unchanged on failure.
//
// Callers retain responsibility for their own grammar,
// whitespace rules and out-of-range behavior.
inline std::errc parseDouble(
    std::string_view text, double& value)
{
    if (text.empty())
        return std::errc::invalid_argument;

    double parsed = 0;

    const auto result = fast_float::from_chars(
        text.data(),
        text.data() + text.size(),
        parsed,
        fast_float::chars_format::general);

    if (result.ec != std::errc())
        return result.ec;

    if (result.ptr != text.data() + text.size())
        return std::errc::invalid_argument;

    value = parsed;

    return {};
}

} // namespace nord::base::detail
