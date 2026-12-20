#pragma once

// GMRT headers: a "key : value" header (<file>.hdr) or a "key = value" ASCII
// header (<file>.ahdr). Frequencies are returned in MHz, and the derived
// fields fl, fh, bw and istdatetime are added. Writing is not supported yet.

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "priwo/detail/io.h"
#include "priwo/detail/text.h"
#include "priwo/record.h"

namespace priwo {
  namespace gmrt {
    namespace detail {
      enum class Kind {
        str,
        integer,
        number,
        pol,
        number_list,
        flag,
        nullable_number,
        nullable_integer,
        str_list,
        mask
      };

      struct Field {
        const char* label;
        const char* name;
        Kind kind;
      };

      inline const std::vector<Field>& hdr_fields() {
        static const std::vector<Field> f = {
            {"Site", "site", Kind::str},
            {"Observer", "observer", Kind::str},
            {"Proposal", "proposal", Kind::str},
            {"Array Mode", "beammode", Kind::str},
            {"Observing Mode", "obsmode", Kind::str},
            {"Date", "istdate", Kind::str},
            {"Num Antennas", "nant", Kind::integer},
            {"Antenna List", "antlist", Kind::str},
            {"Num Channels", "nf", Kind::integer},
            {"Channel width", "df", Kind::number},
            {"Frequency Ch.1", "f0", Kind::number},
            {"Num bits/sample", "nbits", Kind::integer},
            {"MJD", "mjdi", Kind::number},
            {"UTC", "isttime", Kind::str},
            {"Source", "source", Kind::str},
            {"Coordinates", "coords", Kind::str},
            {"Obs. Length", "obslen", Kind::integer},
            {"Bad Channels", "badchans", Kind::str},
            {"Bit shift value", "bitshift", Kind::integer},
            {"Sampling Time", "dt", Kind::number},
            {"Polarizations", "npol", Kind::pol},
            {"Drift Rate", "driftrates", Kind::number_list},
        };
        return f;
      }

      inline const std::vector<Field>& ahdr_fields() {
        static const std::vector<Field> f = {
            {"Header file", "fname", Kind::str},
            {"Beam ID", "beamid", Kind::integer},
            {"Host ID", "hostid", Kind::integer},
            {"Host name", "hostname", Kind::str},
            {"GTAC code", "gtaccode", Kind::str},
            {"Observer", "observer", Kind::str},
            {"GTAC title", "gtactitle", Kind::str},
            {"Source", "source", Kind::str},
            {"Source RA (Rad)", "ra", Kind::number},
            {"Source DEC (Rad)", "dec", Kind::number},
            {"Channels", "nf", Kind::integer},
            {"Bandwidth (MHz)", "bw", Kind::number},
            {"Frequency Ch.1  (Hz)", "f0", Kind::number},
            {"Channel width (Hz)", "df", Kind::number},
            {"Sampling time  (uSec)", "dt", Kind::number},
            {"Antenna mask pol1", "maskX", Kind::mask},
            {"Antennas pol1", "antX", Kind::str_list},
            {"Antenna mask pol2", "maskY", Kind::mask},
            {"Antennas pol2", "antY", Kind::str_list},
            {"Beam mode", "beammode", Kind::str},
            {"No. of stokes", "npol", Kind::integer},
            {"Num bits/sample", "nbits", Kind::integer},
            {"De-Disperion DM", "dm", Kind::nullable_number},
            {"PFB", "pfb", Kind::flag},
            {"PFB number of taps", "pfbtaps", Kind::nullable_number},
            {"WALSH", "walsh", Kind::flag},
            {"Broad-band RFI Filter", "rfifilter", Kind::flag},
            {"Date", "istdate", Kind::str},
            {"IST Time", "isttime", Kind::str},
        };
        return f;
      }

      inline const std::vector<Field>& spotlight_fields() {
        static const std::vector<Field> f = {
            {"Header file", "fname", Kind::str},
            {"Beam ID", "beamid", Kind::integer},
            {"Host ID", "hostid", Kind::integer},
            {"Host name", "hostname", Kind::str},
            {"GTAC code", "gtaccode", Kind::str},
            {"Observer", "observer", Kind::str},
            {"GTAC title", "gtactitle", Kind::str},
            {"Source", "source", Kind::str},
            {"Source RA (Rad)", "ra", Kind::number},
            {"Source DEC (Rad)", "dec", Kind::number},
            {"Channels", "nf", Kind::integer},
            {"Bandwidth (MHz)", "bw", Kind::number},
            {"Channel width (Hz)", "df", Kind::number},
            {"Frequency Ch. 0  (Hz)", "f0", Kind::number},
            {"Sampling time  (uSec)", "dt", Kind::number},
            {"Antennas pol1", "antX", Kind::str_list},
            {"Antennas pol2", "antY", Kind::str_list},
            {"Antenna mask pol1", "maskX", Kind::mask},
            {"Antenna mask pol2", "maskY", Kind::mask},
            {"Beam mode", "beammode", Kind::str},
            {"No. of stokes", "npol", Kind::integer},
            {"Num bits/sample", "nbits", Kind::integer},
            {"De-Disperion DM", "dm", Kind::nullable_number},
            {"Total No. of Beams", "nbeams", Kind::nullable_integer},
            {"No. of PC Baselines", "nbaselines", Kind::nullable_integer},
            {"Total No. of Beams/host", "nbeamsperhost", Kind::nullable_integer},
            {"Date", "istdate", Kind::str},
            {"IST Time", "isttime", Kind::str},
        };
        return f;
      }

      inline const Field* lookup(const std::vector<Field>& table, const std::string& label) {
        for (const auto& f : table)
          if (label == f.label) return &f;
        return nullptr;
      }

      inline double number(const std::string& s, const std::string& label) {
        const auto v = priwo::detail::parse_double(s);
        if (!v) throw Error(label + ": cannot parse '" + s + "'");
        return *v;
      }

      inline std::int64_t integer(const std::string& s, const std::string& label) {
        const auto v = priwo::detail::parse_int(s);
        if (!v) throw Error(label + ": cannot parse '" + s + "'");
        return *v;
      }

      /// An antenna mask (decimal, 0x, 0o or 0b) as bits, most significant first.
      inline std::vector<bool> mask(const std::string& s) {
        std::string t = priwo::detail::trim(s);
        for (char& c : t) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        int base = 10;
        if (t.rfind("0x", 0) == 0 || t.rfind("0o", 0) == 0 || t.rfind("0b", 0) == 0) {
          base = t[1] == 'x' ? 16 : t[1] == 'o' ? 8 : 2;
          t.erase(0, 2);
        }
        char* end = nullptr;
        errno = 0;
        const unsigned long long v = t.empty() || t[0] == '-' || t[0] == '+'
                                         ? (errno = EINVAL, 0ULL)
                                         : std::strtoull(t.c_str(), &end, base);
        if (errno != 0 || end != t.c_str() + t.size())
          throw Error("antenna mask: cannot parse '" + s + "'");
        if (v == 0) return {false};
        std::vector<bool> bits;
        for (int i = 63; i >= 0; --i) {
          const bool bit = (v >> i) & 1ULL;
          if (bit || !bits.empty()) bits.push_back(bit);
        }
        return bits;
      }

      inline Value convert(Kind kind, const std::string& value, const std::string& label) {
        switch (kind) {
          case Kind::str:
            return value;
          case Kind::integer:
            return integer(value, label);
          case Kind::number:
            return number(value, label);
          case Kind::pol:
            return std::int64_t{value == "Total I" ? 1 : 4};
          case Kind::number_list: {
            std::vector<double> out;
            std::size_t start = 0;
            while (true) {
              const auto comma = value.find(',', start);
              out.push_back(number(value.substr(start, comma - start), label));
              if (comma == std::string::npos) break;
              start = comma + 1;
            }
            return out;
          }
          case Kind::flag:
            return value == "ON";
          case Kind::nullable_number:
            if (value == "NA") return std::monostate{};
            return number(value, label);
          case Kind::nullable_integer:
            if (value == "NA") return std::monostate{};
            return integer(value, label);
          case Kind::str_list:
            return priwo::detail::tokens(value);
          case Kind::mask:
            return mask(value);
        }
        return std::monostate{};
      }

      inline std::vector<std::string> text_lines(const std::string& text) {
        priwo::detail::LineStyle style;
        return priwo::detail::split_lines(text, style);
      }

      /// Parse "key = value" lines. Lines that start with '#' or a space are
      /// returned in `extras`.
      inline Record parse_equals(const std::string& text, const std::vector<Field>& table,
                                 const std::string& what, std::vector<std::string>& extras) {
        Record h;
        for (const auto& line : text_lines(text)) {
          if (!line.empty() && (line[0] == '#' || line[0] == ' ')) {
            extras.push_back(line);
            continue;
          }
          if (priwo::detail::trim(line).empty()) continue;
          const auto eq = line.find('=');
          if (eq == std::string::npos || line.find('=', eq + 1) != std::string::npos)
            throw Error(what + ": invalid line '" + line + "'");
          const std::string label = priwo::detail::trim(line.substr(0, eq));
          if (const Field* f = lookup(table, label))
            h.set(f->name, convert(f->kind, priwo::detail::trim(line.substr(eq + 1)), label));
        }
        return h;
      }

      inline void require(const Record& h, const std::string& what) {
        if (h.fields.empty()) throw Error(what + ": failed to read header");
        for (const char* name : {"f0", "df", "nf", "dt", "nbits"})
          if (!h.get(name)) throw Error(what + ": missing '" + name + "'");
      }

      inline void require_str(const Record& h, const char* key, const std::string& what) {
        if (!h.str(key)) throw Error(what + ": missing '" + key + "'");
      }

      inline void add_band(Record& h) {
        const auto f0 = h.f64("f0"), df = h.f64("df");
        const auto nf = h.i64("nf");
        if (!f0 || !df || !nf) throw Error("f0/df/nf: wrong type");
        const double width = std::abs(*df);
        const double bw = static_cast<double>(*nf) * width;
        if (*df < 0.0) {
          h.set("fh", *f0);
          h.set("df", width);
          h.set("bw", bw);
          h.set("fl", *f0 - bw + 0.5 * width);
        } else {
          h.set("fl", *f0);
          h.set("bw", bw);
          h.set("fh", *f0 + bw - 0.5 * width);
        }
      }

      inline void add_datetime(Record& h) {
        const auto date = h.str("istdate");
        const auto time = h.str("isttime");
        if (!date) throw Error("missing 'istdate'");
        if (!time) throw Error("missing 'isttime'");
        // Drop the last three characters of the time (sub-millisecond digits).
        const std::string clock = time->size() >= 3 ? time->substr(0, time->size() - 3) : "";
        h.set("istdatetime", *date + " " + clock);
      }

      inline std::vector<std::string> split3(const std::string& s) {
        std::vector<std::string> parts;
        std::size_t start = 0;
        while (true) {
          const auto colon = s.find(':', start);
          parts.push_back(priwo::detail::trim(s.substr(start, colon - start)));
          if (colon == std::string::npos) break;
          start = colon + 1;
        }
        if (parts.size() != 3) throw Error("coords: invalid coordinates '" + s + "'");
        return parts;
      }

      /// The one ':' with whitespace on both sides; npos if none or several.
      inline std::size_t colon(const std::string& line) {
        std::size_t found = std::string::npos;
        for (std::size_t i = 1; i + 1 < line.size(); ++i) {
          if (line[i] == ':' && std::isspace(static_cast<unsigned char>(line[i - 1]))
              && std::isspace(static_cast<unsigned char>(line[i + 1]))) {
            if (found != std::string::npos) return std::string::npos;
            found = i;
          }
        }
        return found;
      }
    }  // namespace detail

    /// Parse the text of a GMRT "key : value" header.
    inline Record parse_hdr(const std::string& text) {
      Record h;
      for (const auto& line : detail::text_lines(text)) {
        if ((!line.empty() && line[0] == '#') || priwo::detail::trim(line).empty()) continue;
        const auto at = detail::colon(line);
        if (at == std::string::npos) throw Error("GMRT header: invalid line '" + line + "'");
        const std::string label = priwo::detail::trim(line.substr(0, at));
        if (const auto* f = detail::lookup(detail::hdr_fields(), label))
          h.set(f->name, detail::convert(f->kind, priwo::detail::trim(line.substr(at + 1)), label));
      }
      detail::require(h, "GMRT header");
      const auto coords = h.str("coords");
      if (!coords) throw Error("GMRT header: missing 'coords'");
      const auto comma = coords->find(',');
      if (comma == std::string::npos || coords->find(',', comma + 1) != std::string::npos)
        throw Error("coords: invalid coordinates '" + *coords + "'");
      const auto r = detail::split3(priwo::detail::trim(coords->substr(0, comma)));
      const auto d = detail::split3(priwo::detail::trim(coords->substr(comma + 1)));
      const std::string ra = r[0] + "h" + r[1] + "m" + r[2] + "s";
      const std::string dec = d[0] + "d" + d[1] + "m" + d[2] + "s";
      h.set("ra", ra);
      h.set("dec", dec);
      h.set("coords", ra + " " + dec);
      const auto dt = h.f64("dt");
      if (!dt) throw Error("dt: wrong type");
      h.set("dt", *dt * 1e6);
      detail::add_band(h);
      detail::add_datetime(h);
      return h;
    }

    /// Parse the text of a GMRT "key = value" ASCII header.
    inline Record parse_ahdr(const std::string& text) {
      const std::string what = "GMRT ASCII header";
      std::vector<std::string> extras;
      Record h = detail::parse_equals(text, detail::ahdr_fields(), what, extras);
      detail::require(h, what);
      detail::require_str(h, "istdate", what);
      detail::require_str(h, "isttime", what);
      // Hz and microseconds to MHz and seconds.
      for (const char* key : {"f0", "df", "dt"}) {
        const auto v = h.f64(key);
        if (!v) throw Error(std::string(key) + ": wrong type");
        h.set(key, *v * 1e-6);
      }
      detail::add_band(h);
      detail::add_datetime(h);
      return h;
    }

    inline Record readhdr(const fs::path& path) {
      try {
        return parse_hdr(priwo::detail::read_file(path));
      } catch (const Error& e) {
        throw Error(path, e.what());
      }
    }

    inline Record readahdr(const fs::path& path) {
      try {
        return parse_ahdr(priwo::detail::read_file(path));
      } catch (const Error& e) {
        throw Error(path, e.what());
      }
    }

    /// Not supported yet: always throws.
    inline void writehdr(const fs::path& path, const Record&) {
      throw Error(path, "writing GMRT headers is not supported");
    }

    /// Not supported yet: always throws.
    inline void writeahdr(const fs::path& path, const Record&) {
      throw Error(path, "writing GMRT ASCII headers is not supported");
    }

  }  // namespace gmrt
}  // namespace priwo
