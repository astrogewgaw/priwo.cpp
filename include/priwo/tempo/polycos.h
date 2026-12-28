#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "priwo/detail/io.h"
#include "priwo/detail/text.h"

namespace priwo::tempo {

  /// One polynomial ephemeris block of a TEMPO polyco file, valid for
  /// `span` minutes around `tmid`. A block that is read and not changed is
  /// written back exactly.
  struct Polyco {
    std::string psr;                 ///< Pulsar name
    std::string date;                ///< Date (dd-MMM-yy)
    std::string utc;                 ///< UTC (hhmmss.ss), as written
    Mjd tmid;                        ///< Reference epoch (MJD)
    double dm = 0.0;                 ///< Dispersion measure (pc cm^-3)
    std::optional<double> doppler;   ///< Doppler shift due to Earth's motion (the file
                                     ///< stores 1e4 times this)
    std::optional<double> log10rms;  ///< Log10 of the fit RMS residual (periods)
    Mjd rphase;                      ///< Reference phase: integer turns and a fraction
    double f0 = 0.0;                 ///< Reference rotation frequency (Hz)
    std::string site;                ///< Observatory code
    int span = 0;                    ///< Data span (minutes)
    double obsfreq = 0.0;            ///< Observing frequency (MHz)
    std::optional<double> binphase;  ///< Binary phase
    std::optional<double> binfreq;   ///< Orbital frequency (1/day)
    std::vector<double> coeffs;      ///< Polynomial coefficients
    std::vector<std::string> raw;    ///< The block's lines as read

    int ncoeff() const { return static_cast<int>(coeffs.size()); }

    /// Compares the values, not the raw text.
    bool same_values(const Polyco& o) const {
      return psr == o.psr && date == o.date && utc == o.utc && tmid == o.tmid && dm == o.dm
             && doppler == o.doppler && log10rms == o.log10rms && rphase == o.rphase && f0 == o.f0
             && site == o.site && span == o.span && obsfreq == o.obsfreq && binphase == o.binphase
             && binfreq == o.binfreq && coeffs == o.coeffs;
    }
  };

  /// A polyco file: blocks and the file's line style.
  struct Polycos {
    std::vector<Polyco> blocks;
    priwo::detail::LineStyle style;
  };

  namespace detail {
    inline double polyco_number(const fs::path& path, const std::string& s, const char* what) {
      const auto v = priwo::detail::parse_double(s);
      if (!v) throw Error(path, std::string("cannot parse ") + what + " '" + s + "'");
      return *v;
    }

    /// Parse one block from lines[start...]. Returns the number of lines used.
    inline std::size_t parse_polyco(const fs::path& path, const std::vector<std::string>& lines,
                                    std::size_t start, Polyco& p) {
      auto t1 = priwo::detail::tokens(lines[start]);
      if (t1.size() == 6) {
        // Doppler and log10(rms) can run together: "0.605-10.064".
        const std::string last = t1.back();
        const auto minus = last.rfind('-');
        if (minus != std::string::npos && minus > 0) {
          t1.back() = last.substr(0, minus);
          t1.push_back(last.substr(minus));
        }
      }
      if (t1.size() < 5) throw Error(path, "a polyco header line needs at least 5 fields");
      if (start + 1 >= lines.size()) throw Error(path, "polyco block is truncated");
      const auto t2 = priwo::detail::tokens(lines[start + 1]);
      if (t2.size() < 6) throw Error(path, "a polyco header line needs at least 6 fields");
      const auto ncoeff = priwo::detail::parse_int(t2[4]);
      if (!ncoeff || *ncoeff < 0) throw Error(path, "cannot parse ncoeff '" + t2[4] + "'");
      const std::size_t nlines = (static_cast<std::size_t>(*ncoeff) + 2) / 3;
      if (start + 2 + nlines > lines.size()) {
        throw Error(path, "polyco coefficients are truncated");
      }
      for (std::size_t i = 0; i < nlines; ++i) {
        for (const auto& c : priwo::detail::tokens(lines[start + 2 + i])) {
          p.coeffs.push_back(polyco_number(path, c, "coefficient"));
        }
      }
      if (p.coeffs.size() != static_cast<std::size_t>(*ncoeff)) {
        throw Error(path, "expected " + std::to_string(*ncoeff) + " coefficients, found "
                              + std::to_string(p.coeffs.size()));
      }
      p.psr = t1[0];
      p.date = t1[1];
      p.utc = t1[2];
      const auto tmid = Mjd::parse(t1[3]);
      if (!tmid) throw Error(path, "cannot parse TMID '" + t1[3] + "'");
      p.tmid = *tmid;
      p.dm = polyco_number(path, t1[4], "DM");
      if (t1.size() > 5) p.doppler = polyco_number(path, t1[5], "doppler") * 1e-4;
      if (t1.size() > 6) p.log10rms = polyco_number(path, t1[6], "log10(rms)");
      const auto rphase = Mjd::parse(t2[0]);
      if (!rphase) throw Error(path, "cannot parse phase '" + t2[0] + "'");
      p.rphase = *rphase;
      p.f0 = polyco_number(path, t2[1], "F0");
      p.site = t2[2];
      const auto span = priwo::detail::parse_int(t2[3]);
      if (!span || *span < 0) throw Error(path, "cannot parse span '" + t2[3] + "'");
      p.span = static_cast<int>(*span);
      p.obsfreq = polyco_number(path, t2[5], "frequency");
      if (t2.size() > 6) p.binphase = polyco_number(path, t2[6], "binary phase");
      if (t2.size() > 7) p.binfreq = polyco_number(path, t2[7], "binary frequency");
      const std::size_t used = 2 + nlines;
      p.raw.assign(lines.begin() + static_cast<std::ptrdiff_t>(start),
                   lines.begin() + static_cast<std::ptrdiff_t>(start + used));
      return used;
    }

    /// Format a block in TEMPO's layout; unchanged blocks as they were.
    inline std::vector<std::string> format_polyco(const fs::path& path, const Polyco& p) {
      using priwo::detail::format;
      using priwo::detail::pad_left;
      using priwo::detail::pad_right;
      if (!p.raw.empty()) {
        Polyco original;
        bool unchanged = false;
        try {
          unchanged
              = parse_polyco(path, p.raw, 0, original) == p.raw.size() && original.same_values(p);
        } catch (const Error&) {
          unchanged = false;  // The raw lines no longer parse: format afresh.
        }
        if (unchanged) return p.raw;
      }
      if (p.coeffs.empty()) throw Error(path, "a polyco block needs coefficients");
      if (!p.tmid.valid() || !p.rphase.valid()) {
        throw Error(path, "polyco fractions must be in [0, 1)");
      }
      for (const std::string* s : {&p.psr, &p.date, &p.utc, &p.site}) {
        if (!priwo::detail::is_token(*s)) {
          throw Error(path, "polyco text must not be empty or have spaces: '" + *s + "'");
        }
      }
      // The site follows F0, and needs a space before it.
      if (p.site.size() > 4) {
        throw Error(path, "polyco site '" + p.site + "' is wider than 4 columns");
      }
      std::string l1 = pad_right(p.psr, 10) + pad_left(p.date, 10) + pad_left(p.utc, 11)
                       + pad_left(p.tmid.format(11), 20) + format("%21.6f", p.dm);
      if (p.doppler) {
        l1 += format("%7.3f", *p.doppler * 1e4);
        if (p.log10rms) l1 += format("%7.3f", *p.log10rms);
      }
      std::string l2 = pad_left(p.rphase.format(6), 20) + format("%18.12f", p.f0)
                       + pad_left(p.site, 5)
                       + format("%5d%5d%15.3f", p.span, p.ncoeff(), p.obsfreq);
      if (p.binphase) {
        l2 += pad_left(priwo::detail::display(*p.binphase), 10);
        if (p.binfreq) l2 += " " + priwo::detail::display(*p.binfreq);
      }
      std::vector<std::string> out = {l1, pad_right(l2, 79)};
      for (std::size_t i = 0; i < p.coeffs.size(); i += 3) {
        std::string row;
        for (std::size_t j = i; j < p.coeffs.size() && j < i + 3; ++j) {
          row += pad_left(format("%.16E", p.coeffs[j]), 25);
        }
        out.push_back(row);
      }
      return out;
    }
  }  // namespace detail

  /// Read a TEMPO polyco file. Blank lines between blocks are skipped.
  inline Polycos readpolycos(const fs::path& path) {
    Polycos out;
    const auto lines = priwo::detail::split_lines(priwo::detail::read_file(path), out.style);
    std::size_t i = 0;
    while (i < lines.size()) {
      if (priwo::detail::trim(lines[i]).empty()) {
        ++i;
        continue;
      }
      Polyco p;
      i += detail::parse_polyco(path, lines, i, p);
      out.blocks.push_back(std::move(p));
    }
    return out;
  }

  /// Write a TEMPO polyco file. The file is written atomically.
  inline void writepolycos(const fs::path& path, const Polycos& polycos) {
    std::vector<std::string> lines;
    for (const auto& p : polycos.blocks) {
      for (auto& l : detail::format_polyco(path, p)) lines.push_back(std::move(l));
    }
    priwo::detail::write_file(path, priwo::detail::join_lines(lines, polycos.style));
  }

}  // namespace priwo::tempo
