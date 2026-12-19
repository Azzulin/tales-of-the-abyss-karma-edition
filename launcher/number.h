#pragma once

// Fractions as text with a '.', whatever the process locale is: GTK sets the user's, and snprintf / strtod follow it
// ("59,94" in Brazilian Portuguese or German).

#include <charconv>
#include <optional>
#include <string>
#include <string_view>
#include <version>

// The double versions of from_chars / to_chars are not in every macOS we run on; there a stream with the C locale.
#if !defined(TOA_NUMBER_STREAM) && (!defined(__cpp_lib_to_chars) || __cpp_lib_to_chars < 201611L)
#define TOA_NUMBER_STREAM 1
#endif
#if defined(TOA_NUMBER_STREAM)
#include <locale>
#include <sstream>
#endif

namespace toa
{
    // A finite number. Reading it back gives the same double.
    inline std::string numberText(double value)
    {
#if defined(TOA_NUMBER_STREAM)
        std::ostringstream out;
        out.imbue(std::locale::classic());
        out.precision(17);
        out << value;
        return out.str();
#else
        char text[32];
        const auto [end, error] = std::to_chars(text, text + sizeof(text), value);
        return error == std::errc{} ? std::string(text, end) : std::string("0");
#endif
    }

    // The whole text as a number, or nothing.
    inline std::optional<double> parseNumber(std::string_view text)
    {
        double value = 0.0;
#if defined(TOA_NUMBER_STREAM)
        std::istringstream in{std::string(text)};
        in.imbue(std::locale::classic());
        in >> std::noskipws >> value;
        if (in.fail() || in.peek() != std::istringstream::traits_type::eof())
            return std::nullopt;
#else
        const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
        if (error != std::errc{} || end != text.data() + text.size())
            return std::nullopt;
#endif
        return value;
    }
} // namespace toa
