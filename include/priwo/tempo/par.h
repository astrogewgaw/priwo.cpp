#pragma once

#include <optional>
#include <string>
#include <vector>

#include "priwo/detail/io.h"
#include "priwo/detail/text.h"

namespace priwo {
  namespace tempo {

    /// A par-file parameter line: NAME [selector] VALUE [FIT [ERROR]] [extra...].
    /// Values keep the text they were written with. A parameter that is read
    /// and not changed is written back exactly.
    struct Param {
      std::string name;                   ///< As written; case is kept
      std::vector<std::string> selector;  ///< For JUMP, EFAC, T2EQUAD, ...: the TOAs it applies
                                          ///< to, e.g. {"-fe", "L-wide"}; empty otherwise
      std::string value;                  ///< The value, exactly as written
      std::optional<std::string> fit;     ///< The fit flag, as written
      std::optional<std::string> err;     ///< The uncertainty, as written
      std::vector<std::string> extra;     ///< Any further tokens
      std::optional<std::string> raw;     ///< The line as read

      /// Compares the fields, not the raw text.
      bool same_fields(const Param& o) const {
        return name == o.name && selector == o.selector && value == o.value && fit == o.fit
               && err == o.err && extra == o.extra;
      }

      std::optional<double> as_double() const { return priwo::detail::parse_double(value); }
      std::optional<Mjd> as_mjd() const { return Mjd::parse(value); }
      bool is_fitted() const {
        const auto f = fit ? priwo::detail::parse_int(*fit) : std::nullopt;
        return f && *f != 0;
      }
      std::optional<double> err_double() const {
        return err ? priwo::detail::parse_double(*err) : std::nullopt;
      }
    };

    /// One line of a par file: a parameter, a comment or a blank line.
    struct ParLine {
      enum class Kind { param, comment, blank };
      Kind kind = Kind::param;
      Param param;       ///< For Kind::param
      std::string text;  ///< For comments and blank lines, verbatim
    };

    namespace detail {
      inline bool upper_equals(const std::string& a, const char* b) {
        std::string u = a;
        for (char& c : u) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return u == b;
      }

      /// Parameters that take a selector before their value.
      inline bool is_mask(const std::string& name) {
        std::string n = name;
        for (char& c : n) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        for (const char* m : {"JUMP", "EFAC", "EQUAD", "T2EFAC", "T2EQUAD", "ECORR", "T2ECORR",
                              "TNECORR", "TNEF", "TNEQ", "DMJUMP", "DMEFAC", "DMEQUAD"})
          if (n == m) return true;
        return n.size() >= 6 && n.rfind("FD", 0) == 0 && n.compare(n.size() - 4, 4, "JUMP") == 0;
      }

      /// Names that mean the same parameter.
      inline bool same_name(const std::string& a, const std::string& b) {
        auto upper = [](std::string s) {
          for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
          return s;
        };
        const std::string x = upper(a), y = upper(b);
        if (x == y) return true;
        const std::vector<std::vector<std::string>> aliases = {
            {"RAJ", "RA"},        {"DECJ", "DEC"},         {"ECC", "E"},
            {"ELONG", "LAMBDA"},  {"ELAT", "BETA"},        {"PMELONG", "PMLAMBDA"},
            {"PMELAT", "PMBETA"}, {"PSR", "PSRJ", "PSRB"},
        };
        for (const auto& group : aliases) {
          bool hx = false, hy = false;
          for (const auto& n : group) {
            hx = hx || n == x;
            hy = hy || n == y;
          }
          if (hx && hy) return true;
        }
        return false;
      }
    }  // namespace detail

    /// Parse one parameter line.
    inline Param parse_param(const std::string& line) {
      const auto t = priwo::detail::tokens(line);
      Param p;
      p.raw = line;
      if (t.empty()) return p;
      p.name = t[0];
      std::size_t next = 1;
      if (detail::is_mask(p.name) && next < t.size()) {
        const std::string& first = t[next];
        std::size_t n = 0;
        if (first[0] == '-' && !priwo::detail::parse_double(first)) {
          n = 2;
        } else if (detail::upper_equals(first, "MJD") || detail::upper_equals(first, "FREQ")) {
          n = 3;
        } else if (detail::upper_equals(first, "TEL") || detail::upper_equals(first, "NAME")) {
          n = 2;
        }
        n = std::min(n, t.size() - next);
        p.selector.assign(t.begin() + static_cast<std::ptrdiff_t>(next),
                          t.begin() + static_cast<std::ptrdiff_t>(next + n));
        next += n;
      }
      if (next < t.size()) p.value = t[next++];
      const std::size_t more = t.size() - next;
      if (more == 1) {
        if (t[next].size() == 1 && priwo::detail::all_digits(t[next]))
          p.fit = t[next];
        else
          p.err = t[next];
      } else if (more >= 2) {
        p.fit = t[next];
        p.err = t[next + 1];
        p.extra.assign(t.begin() + static_cast<std::ptrdiff_t>(next + 2), t.end());
      }
      return p;
    }

    /// Format a parameter: as it was read, if unchanged.
    inline std::string format_param(const Param& p) {
      using priwo::detail::pad_left;
      using priwo::detail::pad_right;
      if (p.raw && parse_param(*p.raw).same_fields(p)) return *p.raw;
      std::string head = p.name;
      for (const auto& s : p.selector) head += " " + s;
      std::string line = pad_right(head, 15) + " " + pad_left(p.value, 25);
      if (p.fit)
        line += " " + pad_left(*p.fit, 2);
      else if (p.err)
        line += "   ";
      if (p.err) line += " " + pad_left(*p.err, 20);
      for (const auto& x : p.extra) line += " " + x;
      return line;
    }

    /// A TEMPO/TEMPO2 par file, kept line by line: reading and writing a file
    /// reproduces it byte for byte, and only changed parameters are
    /// reformatted.
    struct ParFile {
      std::vector<ParLine> lines;
      priwo::detail::LineStyle style;

      /// The first parameter with this name (case-insensitive; RA/RAJ,
      /// E/ECC, ELONG/LAMBDA and similar aliases match each other).
      const Param* get(const std::string& name) const {
        for (const auto& l : lines)
          if (l.kind == ParLine::Kind::param && detail::same_name(l.param.name, name))
            return &l.param;
        return nullptr;
      }
      Param* get(const std::string& name) {
        for (auto& l : lines)
          if (l.kind == ParLine::Kind::param && detail::same_name(l.param.name, name))
            return &l.param;
        return nullptr;
      }

      /// Set the value of a parameter, adding it at the end if absent.
      void set(const std::string& name, const std::string& value) {
        if (Param* p = get(name)) {
          p->value = value;
          return;
        }
        ParLine l;
        l.param.name = name;
        l.param.value = value;
        lines.push_back(std::move(l));
      }

      std::optional<double> number(const std::string& name) const {
        const Param* p = get(name);
        return p ? p->as_double() : std::nullopt;
      }
      std::optional<Mjd> mjd(const std::string& name) const {
        const Param* p = get(name);
        return p ? p->as_mjd() : std::nullopt;
      }
      std::optional<std::string> str(const std::string& name) const {
        const Param* p = get(name);
        return p ? std::optional<std::string>(p->value) : std::nullopt;
      }
    };

    /// Read a par file.
    inline ParFile readpar(const fs::path& path) {
      ParFile par;
      for (auto& line : priwo::detail::split_lines(priwo::detail::read_file(path), par.style)) {
        ParLine l;
        const auto start = line.find_first_not_of(" \t\r\v\f");
        if (start == std::string::npos) {
          l.kind = ParLine::Kind::blank;
          l.text = line;
        } else if (line[start] == '#' || line == "C" || line.rfind("C ", 0) == 0) {
          l.kind = ParLine::Kind::comment;
          l.text = line;
        } else {
          l.param = parse_param(line);
        }
        par.lines.push_back(std::move(l));
      }
      return par;
    }

    /// Write a par file. The file is written atomically.
    inline void writepar(const fs::path& path, const ParFile& par) {
      std::vector<std::string> out;
      for (const auto& l : par.lines)
        out.push_back(l.kind == ParLine::Kind::param ? format_param(l.param) : l.text);
      priwo::detail::write_file(path, priwo::detail::join_lines(out, par.style));
    }

  }  // namespace tempo
}  // namespace priwo
