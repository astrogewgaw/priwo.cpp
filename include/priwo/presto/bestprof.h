#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "priwo/detail/io.h"
#include "priwo/detail/text.h"

namespace priwo::presto {

  /// One "# key = value" header line of a .bestprof file.
  struct BestprofEntry {
    std::string key;    ///< E.g. "P_topo (ms)"
    char sep = '=';     ///< '=', or '<' for an upper limit (Prob(Noise))
    std::string value;  ///< Exactly as written, e.g. "5.85347537656615  +/- 5.16e-08"
    bool operator==(const BestprofEntry& o) const {
      return key == o.key && sep == o.sep && value == o.value;
    }
  };

  /// A PRESTO .bestprof file: prepfold's summary and best profile. The
  /// header is kept as text, entry by entry, so that every value keeps the
  /// digits PRESTO printed; the accessors parse values on demand.
  struct Bestprof {
    std::vector<BestprofEntry> header;  ///< The header entries, in order
    std::vector<double> data;           ///< The profile, one value per bin
    bool crlf = false;                  ///< Lines end in "\r\n"

    /// The value of a header entry, trimmed; empty if absent.
    std::optional<std::string> get(const std::string& key) const {
      for (const auto& e : header) {
        if (e.key == key) return priwo::detail::trim(e.value);
      }
      return std::nullopt;
    }

    /// The leading number of a header entry; empty if absent or "N/A".
    std::optional<double> number(const std::string& key) const {
      const auto v = get(key);
      if (!v) return std::nullopt;
      const auto words = priwo::detail::tokens(*v);
      if (words.empty()) return std::nullopt;
      return priwo::detail::parse_double(words[0]);
    }

    /// A "value +/- error" entry; empty if absent or "N/A".
    std::optional<std::pair<double, double>> with_error(const std::string& key) const {
      const auto v = get(key);
      if (!v) return std::nullopt;
      const auto at = v->find("+/-");
      if (at == std::string::npos) return std::nullopt;
      const auto a = priwo::detail::parse_double(v->substr(0, at));
      const auto b = priwo::detail::parse_double(v->substr(at + 3));
      if (!a || !b) return std::nullopt;
      return std::make_pair(*a, *b);
    }

    /// The topocentric epoch, at full precision.
    std::optional<Mjd> epoch_topo() const {
      const auto v = get("Epoch_topo");
      return v ? Mjd::parse(*v) : std::nullopt;
    }

    /// The barycentric epoch, at full precision.
    std::optional<Mjd> epoch_bary() const {
      const auto v = get("Epoch_bary");
      return v ? Mjd::parse(*v) : std::nullopt;
    }

    std::size_t nbins() const { return data.size(); }
  };

  namespace detail {
    inline constexpr const char* bestprof_rule
        = "######################################################";
    /// Width of the key column, after "# ".
    inline constexpr std::size_t bestprof_key_width = 17;

    /// Check that the profile is as long as the header says, if it does.
    inline void check_nbins(const fs::path& path, const Bestprof& bp) {
      const auto nbins = bp.number("Profile Bins");
      if (nbins && *nbins != static_cast<double>(bp.data.size())) {
        throw Error(path, "profile has " + std::to_string(bp.data.size())
                              + " bins, but the header says " + *bp.get("Profile Bins"));
      }
    }

    inline Bestprof parse_bestprof(const fs::path& path, const std::string& raw) {
      Bestprof bp;
      bp.crlf = raw.find("\r\n") != std::string::npos;
      priwo::detail::LineStyle style;
      const auto lines
          = priwo::detail::split_lines(bp.crlf ? priwo::detail::from_crlf(raw) : raw, style);
      std::size_t i = 0;
      bool ruled = false;
      for (; i < lines.size(); ++i) {
        const std::string& line = lines[i];
        if (line.rfind("##", 0) == 0) {
          ruled = true;
          ++i;
          break;
        }
        if (line.rfind("# ", 0) != 0) {
          throw Error(path, "line " + std::to_string(i + 1) + ": expected '# key = value'");
        }
        const std::string body = line.substr(2);
        std::size_t at = bestprof_key_width;
        if (body.size() <= at || (body[at] != '=' && body[at] != '<')) {
          at = body.find_first_of("=<");
          if (at == std::string::npos) {
            throw Error(path, "line " + std::to_string(i + 1) + ": no '=' or '<'");
          }
        }
        std::string value = body.substr(at + 1);
        if (value.rfind("  ", 0) == 0) {
          value.erase(0, 2);
        } else {
          value.erase(0, value.find_first_not_of(" \t") == std::string::npos
                             ? value.size()
                             : value.find_first_not_of(" \t"));
        }
        bp.header.push_back({priwo::detail::trim(body.substr(0, at)), body[at], value});
      }
      if (!ruled) throw Error(path, "no profile");
      for (; i < lines.size(); ++i) {
        if (priwo::detail::trim(lines[i]).empty()) continue;
        const auto words = priwo::detail::tokens(lines[i]);
        if (words.size() != 2) {
          throw Error(path, "line " + std::to_string(i + 1) + ": expected 'bin value'");
        }
        const auto bin = priwo::detail::parse_int(words[0]);
        if (!bin || *bin != static_cast<std::int64_t>(bp.data.size())) {
          throw Error(path, "line " + std::to_string(i + 1) + ": expected bin "
                                + std::to_string(bp.data.size()));
        }
        const auto v = priwo::detail::parse_double(words[1]);
        if (!v) throw Error(path, "line " + std::to_string(i + 1) + ": not a number");
        bp.data.push_back(*v);
      }
      check_nbins(path, bp);
      return bp;
    }

    inline std::string format_bestprof(const fs::path& path, const Bestprof& bp) {
      check_nbins(path, bp);
      using priwo::detail::format;
      std::string s;
      for (const auto& e : bp.header) {
        s += format("# %-17s%c  ", e.key.c_str(), e.sep) + e.value + "\n";
      }
      s += std::string(bestprof_rule) + "\n";
      for (std::size_t i = 0; i < bp.data.size(); ++i) s += format("%4zu  %.7g\n", i, bp.data[i]);
      return bp.crlf ? priwo::detail::to_crlf(s) : s;
    }
  }  // namespace detail

  /// Read a PRESTO .bestprof file.
  inline Bestprof readbestprof(const fs::path& path) {
    return detail::parse_bestprof(path, priwo::detail::read_file(path));
  }

  /// Write a PRESTO .bestprof file, as prepfold does. The file is written
  /// atomically.
  inline void writebestprof(const fs::path& path, const Bestprof& bp) {
    priwo::detail::write_file(path, detail::format_bestprof(path, bp));
  }

}  // namespace priwo::presto
