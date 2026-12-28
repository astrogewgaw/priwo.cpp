#pragma once

#include <algorithm>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "priwo/detail/io.h"
#include "priwo/detail/text.h"
#include "priwo/tempo/par.h"

namespace priwo::tempo {

  /// The format of a TOA line (TEMPO's toa.txt).
  enum class TimFormat { princeton, parkes, itoa, tempo2 };

  /// A time of arrival. A TOA that is read and not changed is written back
  /// exactly; otherwise it is formatted afresh.
  struct Toa {
    TimFormat format = TimFormat::tempo2;
    std::string name;                    ///< Profile/data file name, or the pulsar for ITOA
    double freq = 0.0;                   ///< Observing frequency (MHz)
    Mjd mjd;                             ///< The TOA
    double error = 0.0;                  ///< Uncertainty (us)
    std::string site;                    ///< Observatory code
    std::optional<double> dm_offset;     ///< DM correction (Princeton, ITOA)
    std::optional<double> phase_offset;  ///< Phase offset (Parkes)
    std::vector<std::pair<std::string, std::string>> flags;  ///< TEMPO2 flags, without '-'
    std::size_t mjd_decimals = 0;    ///< Digits after the point to write the MJD with
    std::optional<std::string> raw;  ///< The line as read

    /// Compares the fields, not the raw text.
    bool same_fields(const Toa& o) const {
      return format == o.format && name == o.name && freq == o.freq && mjd == o.mjd
             && error == o.error && site == o.site && dm_offset == o.dm_offset
             && phase_offset == o.phase_offset && flags == o.flags
             && mjd_decimals == o.mjd_decimals;
    }

    /// The value of a TEMPO2 flag (without its '-').
    std::optional<std::string> flag(const std::string& key) const {
      for (const auto& [k, v] : flags) {
        if (k == key) return v;
      }
      return std::nullopt;
    }
  };

  /// One line of a .tim file.
  struct TimLine {
    enum class Kind { toa, command, comment, blank };
    Kind kind = Kind::toa;
    Toa toa;           ///< For Kind::toa
    std::string text;  ///< For the others, verbatim
  };

  namespace detail {
    inline bool is_princeton(const std::string& l) {
      if (l.size() < 2 || l[1] != ' ') return false;
      const char c = l[0];
      return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || c == '@';
    }

    inline bool is_comment(const std::string& l) {
      return l.rfind("C ", 0) == 0 || l.rfind("c ", 0) == 0 || l.rfind('#', 0) == 0
             || l.rfind("CC ", 0) == 0 || l == "C";
    }

    inline bool is_command(const std::string& l) {
      const auto t = priwo::detail::tokens(l);
      if (t.empty()) return false;
      for (const char* c :
           {"DITHER", "EFAC", "EMAX", "EMAP",   "EMIN",  "EQUAD",  "FMAX",  "FMIN",   "INCLUDE",
            "INFO",   "JUMP", "MODE", "NOSKIP", "PHA1",  "PHA2",   "PHASE", "SEARCH", "SIGMA",
            "SIM",    "SKIP", "TIME", "TRACK",  "ZAWGT", "FORMAT", "END"}) {
        if (upper_equals(t[0], c)) return true;
      }
      return false;
    }

    inline std::size_t decimals(const std::string& s) {
      const std::string t = priwo::detail::trim(s);
      const auto dot = t.find('.');
      return dot == std::string::npos ? 0 : t.size() - dot - 1;
    }

    inline double toa_number(const fs::path& path, const std::string& s, const char* what,
                             std::size_t line) {
      const std::string t = priwo::detail::trim(s);
      const auto v = priwo::detail::parse_double(t);
      if (!v) {
        throw Error(path,
                    "line " + std::to_string(line) + ": cannot parse " + what + " '" + t + "'");
      }
      return *v;
    }

    inline std::optional<double> toa_opt(const fs::path& path, const std::string& s,
                                         const char* what, std::size_t line) {
      if (priwo::detail::trim(s).empty()) return std::nullopt;
      return toa_number(path, s, what, line);
    }

    inline void toa_mjd(const fs::path& path, Toa& t, const std::string& s, std::size_t line) {
      const auto m = Mjd::parse(s);
      if (!m) {
        throw Error(path, "line " + std::to_string(line) + ": cannot parse TOA '"
                              + priwo::detail::trim(s) + "'");
      }
      t.mjd = *m;
      t.mjd_decimals = decimals(s);
    }

    /// `v` with at least `decimals` decimals, and as many more as it takes to
    /// read back the same double.
    inline std::string at_least(double v, int decimals) {
      using priwo::detail::format;
      using priwo::detail::to_double;
      for (; decimals <= 17; ++decimals) {
        std::string s = format("%.*f", decimals, v);
        if (to_double(s) == v) return s;
      }
      for (int digits = 1; digits < 17; ++digits) {
        std::string s = format("%.*g", digits, v);
        if (to_double(s) == v) return s;
      }
      return format("%.17g", v);
    }
  }  // namespace detail

  /// Parse a TOA line in a known format. `path` and `line` are for errors.
  inline Toa parse_toa(const std::string& l, TimFormat format, const fs::path& path = {},
                       std::size_t line = 0) {
    using priwo::detail::cols;
    using priwo::detail::trim;
    Toa t;
    t.format = format;
    t.raw = l;
    switch (format) {
      case TimFormat::princeton:
        t.site = cols(l, 0, 1);
        t.name = trim(cols(l, 2, 15));
        t.freq = detail::toa_number(path, cols(l, 15, 24), "frequency", line);
        detail::toa_mjd(path, t, cols(l, 24, 44), line);
        t.error = detail::toa_number(path, cols(l, 44, 53), "uncertainty", line);
        t.dm_offset = detail::toa_opt(path, cols(l, 68, 78), "DM correction", line);
        break;
      case TimFormat::parkes:
        t.name = trim(cols(l, 1, 25));
        t.freq = detail::toa_number(path, cols(l, 25, 34), "frequency", line);
        detail::toa_mjd(path, t, cols(l, 34, 55), line);
        t.phase_offset = detail::toa_opt(path, cols(l, 55, 63), "phase offset", line);
        t.error = detail::toa_number(path, cols(l, 63, 71), "uncertainty", line);
        t.site = cols(l, 79, 80);
        break;
      case TimFormat::itoa:
        t.name = trim(cols(l, 0, 9));
        detail::toa_mjd(path, t, cols(l, 9, 28), line);
        t.error = detail::toa_number(path, cols(l, 28, 34), "uncertainty", line);
        t.freq = detail::toa_number(path, cols(l, 34, 45), "frequency", line);
        t.dm_offset = detail::toa_opt(path, cols(l, 45, 55), "DM correction", line);
        t.site = trim(cols(l, 57, 59));
        break;
      case TimFormat::tempo2: {
        const auto tok = priwo::detail::tokens(l);
        if (tok.size() < 5) {
          throw Error(path,
                      "line " + std::to_string(line) + ": a TEMPO2 TOA needs at least 5 fields");
        }
        t.name = tok[0];
        t.freq = detail::toa_number(path, tok[1], "frequency", line);
        detail::toa_mjd(path, t, tok[2], line);
        t.error = detail::toa_number(path, tok[3], "uncertainty", line);
        t.site = tok[4];
        for (std::size_t i = 5; i < tok.size(); i += 2) {
          const std::string& k = tok[i];
          if (k.size() < 2 || k[0] != '-' || priwo::detail::parse_double(k)) {
            throw Error(path,
                        "line " + std::to_string(line) + ": expected a -flag, found '" + k + "'");
          }
          t.flags.emplace_back(k.substr(1), i + 1 < tok.size() ? tok[i + 1] : "");
        }
        break;
      }
    }
    return t;
  }

  /// Format a TOA: as it was read, if unchanged; otherwise afresh, throwing
  /// if a field does not fit its column, or would not read back. The MJD is
  /// rounded to the decimals that fit. Fields that the format has no place for
  /// (flags outside TEMPO2, a DM or phase offset in it) are left out.
  inline std::string format_toa(const Toa& t, const fs::path& path = {}) {
    using priwo::detail::format;
    using priwo::detail::pad_left;
    using priwo::detail::pad_right;
    if (t.raw) {
      bool unchanged = false;
      try {
        unchanged = parse_toa(*t.raw, t.format).same_fields(t);
      } catch (const Error&) {
        unchanged = false;  // The raw line no longer parses: format afresh.
      }
      if (unchanged) return *t.raw;
    }
    if (!t.mjd.valid()) throw Error(path, "the fraction of a TOA must be in [0, 1)");
    // The most decimals that fit: any number, 14 in 20 columns, or 13.
    int decimals = static_cast<int>(std::max<std::size_t>(t.mjd_decimals, 1));
    if (t.format == TimFormat::princeton) {
      decimals = std::min(decimals, 14);
    } else if (t.format != TimFormat::tempo2) {
      decimals = std::min(decimals, 13);
    }
    const std::string m = t.mjd.format(decimals);
    auto fit = [&](const std::string& s, std::size_t width, const char* what) {
      if (s.size() > width) {
        throw Error(path, std::string(what) + " '" + s + "' is wider than " + std::to_string(width)
                              + " columns");
      }
    };
    auto fixed = [&](std::size_t width) {
      const auto dot = m.find('.');
      const std::string ip = m.substr(0, dot);
      const std::string fp = dot == std::string::npos ? "" : m.substr(dot + 1);
      fit(ip, width, "TOA");
      return pad_left(ip, width) + "." + pad_right(fp, 13);
    };
    auto number = [&](double v, int width, int places, const char* what) {
      std::string s = format("%*.*f", width, places, v);
      fit(s, static_cast<std::size_t>(width), what);
      return s;
    };
    // An uncertainty that would become zero is an error.
    auto error = [&](int width) {
      std::string s = number(t.error, width, 2, "uncertainty");
      if (t.error != 0.0 && priwo::detail::to_double(s) == 0.0) {
        throw Error(path, "uncertainty " + detail::at_least(t.error, 3)
                              + " is too small for this TOA format");
      }
      return s;
    };
    switch (t.format) {
      case TimFormat::princeton: {
        fit(t.site, 1, "site");
        if (t.site.empty()) throw Error(path, "a Princeton TOA needs a site code");
        fit(t.name, 13, "name");
        fit(m, 20, "TOA");
        std::string s = t.site + " " + pad_right(t.name, 13) + number(t.freq, 9, 3, "frequency")
                        + pad_left(m, 20) + error(9);
        if (t.dm_offset) s += std::string(15, ' ') + number(*t.dm_offset, 10, 4, "DM correction");
        return s;
      }
      case TimFormat::parkes: {
        fit(t.site, 1, "site");
        fit(t.name, 24, "name");
        return " " + pad_right(t.name, 24) + number(t.freq, 9, 3, "frequency") + fixed(7)
               + number(t.phase_offset.value_or(0.0), 8, 2, "phase offset") + error(8)
               + std::string(8, ' ') + t.site;
      }
      case TimFormat::itoa: {
        fit(t.site, 2, "site");
        fit(t.name, 9, "name");
        return pad_right(t.name, 9) + fixed(5) + error(6) + number(t.freq, 11, 4, "frequency")
               + number(t.dm_offset.value_or(0.0), 10, 6, "DM correction") + "  "
               + pad_right(t.site, 2);
      }
      case TimFormat::tempo2: {
        using priwo::detail::is_token;
        if (!is_token(t.name) || !is_token(t.site)) {
          throw Error(path, "TEMPO2 TOAs need a name and a site, without spaces");
        }
        std::string s = t.name + " " + detail::at_least(t.freq, 6) + " " + m + " "
                        + detail::at_least(t.error, 3) + " " + t.site;
        for (const auto& [k, v] : t.flags) {
          // Only the last flag may lack a value.
          if (!is_token(k) || (!is_token(v) && !(v.empty() && &k == &t.flags.back().first))) {
            throw Error(path, "TEMPO2 flags and their values must not be empty or have spaces");
          }
          s += " -";
          s += k;
          s += ' ';
          s += v;
        }
        return s;
      }
    }
    return std::string();
  }

  /// A .tim file in the Princeton, Parkes, ITOA or TEMPO2 format. Every line
  /// is kept; line types are told apart as PINT does (pint.toa._toa_format),
  /// except that after "FORMAT 1" no line is taken for a Princeton or Parkes TOA.
  struct TimFile {
    std::vector<TimLine> lines;
    priwo::detail::LineStyle style;

    std::vector<const Toa*> toas() const {
      std::vector<const Toa*> out;
      for (const auto& l : lines) {
        if (l.kind == TimLine::Kind::toa) out.push_back(&l.toa);
      }
      return out;
    }
  };

  /// Read a .tim file. INCLUDEd files are not read.
  inline TimFile readtim(const fs::path& path) {
    TimFile tim;
    const auto raw = priwo::detail::split_lines(priwo::detail::read_file(path), tim.style);
    bool tempo2 = false;
    for (std::size_t i = 0; i < raw.size(); ++i) {
      const std::string& l = raw[i];
      const std::size_t no = i + 1;
      TimLine line;
      if (!tempo2 && detail::is_princeton(l)) {
        line.toa = parse_toa(l, TimFormat::princeton, path, no);
      } else if (detail::is_comment(l)) {
        line.kind = TimLine::Kind::comment;
        line.text = l;
      } else if (detail::is_command(l)) {
        line.kind = TimLine::Kind::command;
        line.text = l;
        const auto t = priwo::detail::tokens(l);
        if (detail::upper_equals(t[0], "FORMAT")) tempo2 = t.size() > 1 && t[1] == "1";
      } else if (priwo::detail::trim(l).empty()) {
        line.kind = TimLine::Kind::blank;
        line.text = l;
      } else if (!tempo2 && l[0] == ' ' && l.size() > 41 && l[41] == '.') {
        line.toa = parse_toa(l, TimFormat::parkes, path, no);
      } else if (tempo2 || l.size() > 80) {
        line.toa = parse_toa(l, TimFormat::tempo2, path, no);
      } else if (!std::isspace(static_cast<unsigned char>(l[0])) && l.size() > 14
                 && !std::isspace(static_cast<unsigned char>(l[1])) && l[14] == '.') {
        line.toa = parse_toa(l, TimFormat::itoa, path, no);
      } else {
        throw Error(path, "line " + std::to_string(no) + ": unrecognised line '" + l + "'");
      }
      tim.lines.push_back(std::move(line));
    }
    return tim;
  }

  /// Write a .tim file. Nothing is written if a TOA cannot be formatted.
  inline void writetim(const fs::path& path, const TimFile& tim) {
    std::vector<std::string> out;
    out.reserve(tim.lines.size());
    for (const auto& l : tim.lines) {
      out.push_back(l.kind == TimLine::Kind::toa ? format_toa(l.toa, path) : l.text);
    }
    priwo::detail::write_file(path, priwo::detail::join_lines(out, tim.style));
  }

}  // namespace priwo::tempo
