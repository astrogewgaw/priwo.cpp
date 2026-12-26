#pragma once

// Helpers for line-oriented text formats, and MJDs with sub-nanosecond
// precision.

#include <algorithm>
#include <array>
#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "priwo/detail/io.h"

namespace priwo {

  /// A Modified Julian Date, split into an integer day and a fraction of a
  /// day. An MJD near 60000 held in one double resolves only about 1 us; split
  /// like this, it keeps about 0.01 ns. `frac` is always in [0, 1).
  struct Mjd {
    std::int64_t day = 0;
    double frac = 0.0;

    /// Build an MJD from a day and a fraction, normalising the fraction.
    static Mjd make(std::int64_t day, double frac) {
      const double whole = std::floor(frac);
      Mjd m{day + static_cast<std::int64_t>(whole), frac - whole};
      if (m.frac >= 1.0) {
        ++m.day;
        m.frac = 0.0;
      }
      return m;
    }

    /// The MJD as one double, losing precision beyond about 1 us.
    double value() const { return static_cast<double>(day) + frac; }

    /// Format with exactly `decimals` digits after the point, rounding the
    /// fraction and carrying into the day if needed.
    std::string format(int decimals) const {
      std::array<char, 64> buf{};
      std::snprintf(buf.data(), buf.size(), "%.*f", decimals, frac);
      std::string f = buf.data();
      std::int64_t d = day;
      if (f[0] == '1') {
        ++d;
        std::snprintf(buf.data(), buf.size(), "%.*f", decimals, 0.0);
        f = buf.data();
      }
      return std::to_string(d) + f.substr(1);
    }

    /// Parse an MJD written in decimal, keeping every digit of the fraction
    /// that a double can hold. Fortran D exponents are accepted.
    static std::optional<Mjd> parse(std::string_view s);

    bool operator==(const Mjd& o) const { return day == o.day && frac == o.frac; }
    bool operator!=(const Mjd& o) const { return !(*this == o); }
  };

  namespace detail {

    /// How a text file ends its lines, so that a round-trip reproduces it.
    struct LineStyle {
      bool crlf = false;          ///< Lines end in "\r\n" rather than "\n".
      bool final_newline = true;  ///< The last line ends with a terminator.
      bool operator==(const LineStyle& o) const {
        return crlf == o.crlf && final_newline == o.final_newline;
      }
    };

    /// Split text into lines without terminators, recording the line style.
    inline std::vector<std::string> split_lines(const std::string& text, LineStyle& style) {
      style.crlf = text.find("\r\n") != std::string::npos;
      style.final_newline = !text.empty() && text.back() == '\n';
      std::vector<std::string> lines;
      if (text.empty()) return lines;
      std::string_view body = text;
      if (body.back() == '\n') body.remove_suffix(1);
      std::size_t start = 0;
      while (true) {
        const std::size_t end = body.find('\n', start);
        std::string line(body.substr(start, end == std::string_view::npos ? end : end - start));
        if (style.crlf && !line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(std::move(line));
        if (end == std::string_view::npos) break;
        start = end + 1;
      }
      return lines;
    }

    /// Join lines with the given line style.
    inline std::string join_lines(const std::vector<std::string>& lines, const LineStyle& style) {
      const char* eol = style.crlf ? "\r\n" : "\n";
      std::string out;
      for (std::size_t i = 0; i < lines.size(); ++i) {
        out += lines[i];
        if (i + 1 < lines.size() || style.final_newline) out += eol;
      }
      return out;
    }

    /// Replace "\n" by "\r\n".
    inline std::string to_crlf(const std::string& text) {
      std::string out;
      out.reserve(text.size() + text.size() / 32);
      for (char c : text) {
        if (c == '\n') out += '\r';
        out += c;
      }
      return out;
    }

    /// Remove the "\r" of every "\r\n".
    inline std::string from_crlf(const std::string& text) {
      std::string out;
      out.reserve(text.size());
      for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\r' && i + 1 < text.size() && text[i + 1] == '\n') continue;
        out += text[i];
      }
      return out;
    }

    /// Whitespace-separated tokens.
    inline std::vector<std::string> tokens(std::string_view s) {
      std::vector<std::string> out;
      std::size_t i = 0;
      while (i < s.size()) {
        while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
        const std::size_t start = i;
        while (i < s.size() && !std::isspace(static_cast<unsigned char>(s[i]))) ++i;
        if (i > start) out.emplace_back(s.substr(start, i - start));
      }
      return out;
    }

    /// Bytes [a, b) of `line`, clamped to its length.
    inline std::string cols(const std::string& line, std::size_t a, std::size_t b) {
      if (b > line.size()) b = line.size();
      if (a >= b) return std::string();
      return line.substr(a, b - a);
    }

    /// Parse a whole (trimmed) string as a double, accepting Fortran D
    /// exponents. Returns nothing if it is not a number.
    inline std::optional<double> parse_double(std::string_view s) {
      std::string t = trim(std::string(s));
      if (t.empty()) return std::nullopt;
      for (char& c : t) {
        if (c == 'd' || c == 'D') c = 'e';
      }
      char* end = nullptr;
      const double v = std::strtod(t.c_str(), &end);
      if (end != t.c_str() + t.size()) return std::nullopt;
      return v;
    }

    /// Parse a whole (trimmed) string as a base-10 integer.
    inline std::optional<std::int64_t> parse_int(std::string_view s) {
      std::string t = trim(std::string(s));
      if (t.empty()) return std::nullopt;
      char* end = nullptr;
      errno = 0;
      const auto v = std::strtoll(t.c_str(), &end, 10);
      if (end != t.c_str() + t.size() || errno == ERANGE) return std::nullopt;
      return static_cast<std::int64_t>(v);
    }

    inline bool all_digits(std::string_view s) {
      for (char c : s) {
        if (c < '0' || c > '9') return false;
      }
      return true;
    }

    /// The shortest decimal that reads back as `v`, in positional notation
    /// (never with an exponent), as Rust's Display for f64 prints it.
    inline std::string display(double v) {
      if (std::isnan(v)) return "NaN";
      if (std::isinf(v)) return v < 0 ? "-inf" : "inf";
      if (v == 0.0) return std::signbit(v) ? "-0" : "0";
      std::array<char, 64> buf{};
      for (int digits = 1; digits <= 17; ++digits) {
        std::snprintf(buf.data(), buf.size(), "%.*e", digits - 1, v);
        if (std::strtod(buf.data(), nullptr) == v) break;
      }
      std::string e = buf.data();  // [-]d.ddde[+-]xx
      const bool negative = e[0] == '-';
      if (negative) e.erase(0, 1);
      const auto at = e.find('e');
      // snprintf always writes a valid exponent, so it parses.
      const auto exponent
          = static_cast<std::ptrdiff_t>(std::strtol(e.c_str() + at + 1, nullptr, 10));
      std::string mantissa = e.substr(0, at);
      mantissa.erase(std::remove(mantissa.begin(), mantissa.end(), '.'), mantissa.end());
      const auto digits = static_cast<std::ptrdiff_t>(mantissa.size());
      std::string out;
      if (exponent >= 0) {
        // The point goes after digit exponent + 1.
        const std::ptrdiff_t point = exponent + 1;
        if (digits <= point) {
          out = mantissa + std::string(static_cast<std::size_t>(point - digits), '0');
        } else {
          out = mantissa.substr(0, static_cast<std::size_t>(point));
          out += '.';
          out += mantissa.substr(static_cast<std::size_t>(point));
        }
      } else {
        out = "0.";
        out += std::string(static_cast<std::size_t>(-exponent - 1), '0');
        out += mantissa;
      }
      return negative ? "-" + out : out;
    }

    inline std::string pad_left(const std::string& s, std::size_t width) {
      return s.size() >= width ? s : std::string(width - s.size(), ' ') + s;
    }

    inline std::string pad_right(const std::string& s, std::size_t width) {
      return s.size() >= width ? s : s + std::string(width - s.size(), ' ');
    }

  }  // namespace detail

  inline std::optional<Mjd> Mjd::parse(std::string_view s) {
    const std::string t = detail::trim(std::string(s));
    if (t.empty()) return std::nullopt;
    if (t.find_first_of("eEdD") != std::string::npos) {
      const auto v = detail::parse_double(t);
      if (!v) return std::nullopt;
      return Mjd::make(0, *v);
    }
    std::string_view body = t;
    bool negative = false;
    if (body[0] == '-' || body[0] == '+') {
      negative = body[0] == '-';
      body.remove_prefix(1);
    }
    const std::size_t dot = body.find('.');
    const std::string_view ip = body.substr(0, dot);
    const std::string_view fp
        = dot == std::string_view::npos ? std::string_view() : body.substr(dot + 1);
    if ((ip.empty() && fp.empty()) || !detail::all_digits(ip) || !detail::all_digits(fp)) {
      return std::nullopt;
    }
    std::int64_t day = 0;
    if (!ip.empty()) {
      const auto v = detail::parse_int(ip);
      if (!v) return std::nullopt;
      day = *v;
    }
    double frac = 0.0;
    if (!fp.empty()) frac = std::strtod(("0." + std::string(fp)).c_str(), nullptr);
    return negative ? Mjd::make(-day, -frac) : Mjd::make(day, frac);
  }

}  // namespace priwo
