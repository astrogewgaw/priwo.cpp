#pragma once

#include <algorithm>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "priwo/detail/io.h"

namespace priwo {
  namespace tempo {

    /// One polynomial ephemeris block of a TEMPO polyco file.
    struct Polyco {
      std::string psr;                   ///< Pulsar name
      std::string date;                  ///< Date (dd-MMM-yy)
      double utc = 0.0;                  ///< UTC (hhmmss.ss)
      double tmid = 0.0;                 ///< Reference epoch (MJD)
      double dm = 0.0;                   ///< Dispersion measure (pc cm^-3)
      double doppler = 0.0;              ///< Doppler shift due to Earth's motion (1e-4)
      std::optional<double> log10rms;    ///< Log10 of the fit RMS residual (periods)
      double rphase = 0.0;               ///< Reference phase
      double f0 = 0.0;                   ///< Reference rotation frequency (Hz)
      std::string site;                  ///< Observatory code
      int span = 0;                      ///< Data span (minutes)
      double obsfreq = 0.0;              ///< Observing frequency (MHz)
      std::optional<double> binphase;    ///< Binary phase
      std::optional<double> binfreq;     ///< Orbital frequency
      std::vector<double> coeffs;        ///< Polynomial coefficients

      int ncoeff() const { return static_cast<int>(coeffs.size()); }
    };

    namespace detail {
      inline std::vector<std::string> split(const std::string& line) {
        std::istringstream ss(line);
        std::vector<std::string> out;
        for (std::string tok; ss >> tok;) out.push_back(tok);
        return out;
      }

      /// Parse a Fortran-style number, which may use D as its exponent marker.
      inline double fortran_double(std::string s, const char* what) {
        std::replace(s.begin(), s.end(), 'D', 'E');
        std::replace(s.begin(), s.end(), 'd', 'e');
        return priwo::detail::to_double(s, what);
      }
    }  // namespace detail

    /// Read every block of a TEMPO polyco file.
    inline std::vector<Polyco> readpolycos(const fs::path& path) {
      using priwo::detail::to_double;
      using priwo::detail::to_long;
      priwo::detail::File f(path, "rb");
      std::vector<Polyco> polycos;
      std::string line;
      while (f.getline(line)) {
        auto t = detail::split(line);
        if (t.empty()) continue;
        if (t.size() < 6) f.fail("malformed first line of polyco block: '" + line + "'");
        Polyco p;
        p.psr = t[0];
        p.date = t[1];
        p.utc = to_double(t[2], "UTC");
        p.tmid = to_double(t[3], "TMID");
        p.dm = to_double(t[4], "DM");
        p.doppler = to_double(t[5], "DOPPLER");
        if (t.size() > 6) p.log10rms = to_double(t[6], "LOG10RMS");

        if (!f.getline(line)) f.fail("unexpected end of file in polyco block");
        t = detail::split(line);
        if (t.size() < 6) f.fail("malformed second line of polyco block: '" + line + "'");
        p.rphase = to_double(t[0], "RPHASE");
        p.f0 = to_double(t[1], "F0");
        p.site = t[2];
        p.span = static_cast<int>(to_long(t[3], "SPAN"));
        const long ncoeff = to_long(t[4], "NCOEFF");
        if (ncoeff < 0 || ncoeff > 1000) f.fail("invalid number of polyco coefficients");
        p.obsfreq = to_double(t[5], "OBSFREQ");
        if (t.size() > 6) p.binphase = to_double(t[6], "BINPHASE");
        if (t.size() > 7) p.binfreq = to_double(t[7], "BINFREQ");

        while (p.coeffs.size() < static_cast<std::size_t>(ncoeff)) {
          if (!f.getline(line)) f.fail("unexpected end of file in polyco coefficients");
          for (const auto& tok : detail::split(line))
            p.coeffs.push_back(detail::fortran_double(tok, "COEFF"));
        }
        if (p.coeffs.size() != static_cast<std::size_t>(ncoeff))
          f.fail("too many polyco coefficients");
        polycos.push_back(std::move(p));
      }
      return polycos;
    }

    /// Write blocks in TEMPO's polyco layout.
    inline void writepolycos(const fs::path& path, const std::vector<Polyco>& polycos) {
      priwo::detail::File f(path, "wb");
      for (const auto& p : polycos) {
        f.printf("%-10s%10s%11.2f%20.11f%21.6f%7.3f", p.psr.c_str(), p.date.c_str(), p.utc,
                 p.tmid, p.dm, p.doppler);
        if (p.log10rms) f.printf("%7.3f", *p.log10rms);
        f.printf("\n%20.6f%18.12f%5s%5d%5d%15.3f", p.rphase, p.f0, p.site.c_str(), p.span,
                 p.ncoeff(), p.obsfreq);
        if (p.binphase) f.printf("%10.4f", *p.binphase);
        if (p.binfreq) f.printf("%10.4f", *p.binfreq);
        f.printf("\n");
        for (std::size_t i = 0; i < p.coeffs.size(); ++i)
          f.printf("%25.16E%s", p.coeffs[i], (i % 3 == 2 || i + 1 == p.coeffs.size()) ? "\n" : "");
      }
    }

  }  // namespace tempo
}  // namespace priwo
