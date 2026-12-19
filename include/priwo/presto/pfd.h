#pragma once

#include <cctype>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "priwo/detail/io.h"

namespace priwo {
  namespace presto {

    /// A point in (p, p-dot, p-dot-dot) or (f, f-dot, f-dot-dot) space and its
    /// power; PRESTO's `position`.
    struct Position {
      float pow = 0.0f;
      double p1 = 0.0, p2 = 0.0, p3 = 0.0;
    };

    /// Barycentric orbital parameters used in the fold; PRESTO's `orbitparams`.
    struct Orbit {
      double p = 0.0;   ///< Orbital period (s)
      double e = 0.0;   ///< Eccentricity
      double x = 0.0;   ///< Projected semi-major axis (lt-s)
      double w = 0.0;   ///< Longitude of periastron (deg)
      double t = 0.0;   ///< Time since periastron (s)
      double pd = 0.0;  ///< Orbital period derivative (s/yr)
      double wd = 0.0;  ///< Advance of periastron (deg/yr)
    };

    /// A PRESTO prepfold .pfd file.
    struct Pfd {
      int nsub = 0;      ///< Number of frequency subbands folded
      int npart = 0;     ///< Number of folds in time over the integration
      int proflen = 0;   ///< Number of bins per profile
      int numchan = 0;   ///< Number of channels for radio data
      int pstep = 0;     ///< Minimum period stepsize in profile phase bins
      int pdstep = 0;    ///< Minimum p-dot stepsize in profile phase bins
      int dmstep = 0;    ///< Minimum DM stepsize in profile phase bins
      int ndmfact = 0;   ///< 2 * ndmfact * proflen + 1 DMs to search
      int npfact = 0;    ///< 2 * npfact * proflen + 1 periods and p-dots to search
      std::string filenm;     ///< Filename of the folded data
      std::string candnm;     ///< String describing the candidate
      std::string telescope;  ///< Telescope where the observation took place
      std::string pgdev;      ///< PGPLOT device to use
      std::string rastr = "Unknown";   ///< J2000 RA, hh:mm:ss.ssss
      std::string decstr = "Unknown";  ///< J2000 Dec, dd:mm:ss.ssss
      double dt = 0.0;         ///< Sampling interval of the data
      double startT = 0.0;     ///< Fraction of the observation where folding starts
      double endT = 0.0;       ///< Fraction of the observation where folding stops
      double tepoch = 0.0;     ///< Topocentric epoch (MJD)
      double bepoch = 0.0;     ///< Barycentric epoch (MJD)
      double avgvoverc = 0.0;  ///< Average topocentric velocity
      double lofreq = 0.0;     ///< Centre of the lowest radio channel (MHz)
      double chan_wid = 0.0;   ///< Width of each radio channel (MHz)
      double bestdm = 0.0;     ///< Best DM
      Position topo;           ///< Best topocentric p, pd and pdd
      Position bary;           ///< Best barycentric p, pd and pdd
      Position fold;           ///< f, fd and fdd used to fold the data
      Orbit orb;               ///< Orbital parameters used in the fold
      std::vector<double> dms;      ///< DM trials
      std::vector<double> periods;  ///< Period trials
      std::vector<double> pdots;    ///< P-dot trials
      std::vector<double> rawfolds;   ///< Profiles, npart x nsub x proflen
      std::vector<double> stats;      ///< Fold statistics, npart x nsub x 7

      /// Number of values in each foldstats record.
      static constexpr int nstats = 7;

      double& prof(std::size_t part, std::size_t sub, std::size_t bin) {
        return rawfolds[(part * nsub + sub) * proflen + bin];
      }
      double prof(std::size_t part, std::size_t sub, std::size_t bin) const {
        return rawfolds[(part * nsub + sub) * proflen + bin];
      }
      /// Fold statistic k (numdata, data_avg, data_var, numprof, prof_avg,
      /// prof_var, redchi) for a given part and subband.
      double& stat(std::size_t part, std::size_t sub, std::size_t k) {
        return stats[(part * nsub + sub) * nstats + k];
      }
      double stat(std::size_t part, std::size_t sub, std::size_t k) const {
        return stats[(part * nsub + sub) * nstats + k];
      }
    };

    namespace detail {

      class PfdReader {
       public:
        explicit PfdReader(priwo::detail::File& f) : f_(f) {}

        bool swap = false;

        template <typename T>
        T get() {
          T v = f_.template read<T>();
          return swap ? priwo::detail::byteswap(v) : v;
        }

        std::string get_string() {
          const auto len = get<std::int32_t>();
          if (len < 0 || len > 65536) f_.fail("invalid string length in .pfd file");
          std::string s(static_cast<std::size_t>(len), '\0');
          f_.read_bytes(s.data(), s.size());
          return s.substr(0, s.find('\0'));
        }

        std::vector<double> get_doubles(std::size_t n) {
          if (n * sizeof(double) > remaining_) f_.fail(".pfd file is truncated");
          std::vector<double> v;
          f_.read_n(v, n);
          if (swap)
            for (auto& x : v) x = priwo::detail::byteswap(x);
          return v;
        }

        Position get_position() {
          Position p;
          p.pow = get<float>();
          get<float>();  // struct padding
          p.p1 = get<double>();
          p.p2 = get<double>();
          p.p3 = get<double>();
          return p;
        }

        std::uintmax_t remaining_ = 0;

       private:
        priwo::detail::File& f_;
      };

      inline bool is_position_string(const char* s, std::size_t n) {
        for (std::size_t i = 0; i < n; ++i) {
          const char c = s[i];
          if (!std::isdigit(static_cast<unsigned char>(c)) && c != ':' && c != '.' && c != '-' &&
              c != '\0')
            return false;
        }
        return true;
      }

    }  // namespace detail

    /// Read a PRESTO prepfold .pfd file. Byte-swapped files (written on a
    /// machine of the other endianness) are detected and handled.
    inline Pfd readpfd(const fs::path& path) {
      priwo::detail::File f(path, "rb");
      detail::PfdReader r(f);
      Pfd pfd;

      auto numdms = r.get<std::int32_t>();
      auto numperiods = r.get<std::int32_t>();
      auto numpdots = r.get<std::int32_t>();
      pfd.nsub = r.get<std::int32_t>();
      pfd.npart = r.get<std::int32_t>();
      if (pfd.npart < 1 || pfd.npart > 10000) {
        using priwo::detail::byteswap;
        r.swap = true;
        numdms = byteswap(numdms);
        numperiods = byteswap(numperiods);
        numpdots = byteswap(numpdots);
        pfd.nsub = byteswap(pfd.nsub);
        pfd.npart = byteswap(pfd.npart);
      }
      pfd.proflen = r.get<std::int32_t>();
      pfd.numchan = r.get<std::int32_t>();
      pfd.pstep = r.get<std::int32_t>();
      pfd.pdstep = r.get<std::int32_t>();
      pfd.dmstep = r.get<std::int32_t>();
      pfd.ndmfact = r.get<std::int32_t>();
      pfd.npfact = r.get<std::int32_t>();
      if (numdms < 0 || numperiods < 0 || numpdots < 0 || pfd.nsub < 0 || pfd.npart < 1 ||
          pfd.proflen < 0)
        f.fail("invalid dimensions in .pfd file");

      pfd.filenm = r.get_string();
      pfd.candnm = r.get_string();
      pfd.telescope = r.get_string();
      pfd.pgdev = r.get_string();

      // Older .pfd files have no RA/Dec strings: there, these 16 bytes are
      // already dt and startT.
      char pos[16];
      f.read_bytes(pos, sizeof(pos));
      if (detail::is_position_string(pos, sizeof(pos))) {
        pfd.rastr.assign(pos, strnlen(pos, sizeof(pos)));
        char dec[16];
        f.read_bytes(dec, sizeof(dec));
        pfd.decstr.assign(dec, strnlen(dec, sizeof(dec)));
        pfd.dt = r.get<double>();
        pfd.startT = r.get<double>();
      } else {
        std::memcpy(&pfd.dt, pos, sizeof(double));
        std::memcpy(&pfd.startT, pos + sizeof(double), sizeof(double));
        if (r.swap) {
          pfd.dt = priwo::detail::byteswap(pfd.dt);
          pfd.startT = priwo::detail::byteswap(pfd.startT);
        }
      }
      pfd.endT = r.get<double>();
      pfd.tepoch = r.get<double>();
      pfd.bepoch = r.get<double>();
      pfd.avgvoverc = r.get<double>();
      pfd.lofreq = r.get<double>();
      pfd.chan_wid = r.get<double>();
      pfd.bestdm = r.get<double>();
      pfd.topo = r.get_position();
      pfd.bary = r.get_position();
      pfd.fold = r.get_position();
      pfd.orb.p = r.get<double>();
      pfd.orb.e = r.get<double>();
      pfd.orb.x = r.get<double>();
      pfd.orb.w = r.get<double>();
      pfd.orb.t = r.get<double>();
      pfd.orb.pd = r.get<double>();
      pfd.orb.wd = r.get<double>();

      const auto size = priwo::detail::file_size(path);
      const auto here = static_cast<std::uintmax_t>(f.tell());
      r.remaining_ = size > here ? size - here : 0;
      const auto nsub = static_cast<std::size_t>(pfd.nsub);
      const auto npart = static_cast<std::size_t>(pfd.npart);
      const auto proflen = static_cast<std::size_t>(pfd.proflen);
      const std::size_t total = static_cast<std::size_t>(numdms) + numperiods + numpdots +
                                npart * nsub * (proflen + Pfd::nstats);
      if (total * sizeof(double) > r.remaining_) f.fail(".pfd file is truncated");

      pfd.dms = r.get_doubles(static_cast<std::size_t>(numdms));
      pfd.periods = r.get_doubles(static_cast<std::size_t>(numperiods));
      pfd.pdots = r.get_doubles(static_cast<std::size_t>(numpdots));
      pfd.rawfolds = r.get_doubles(npart * nsub * proflen);
      pfd.stats = r.get_doubles(npart * nsub * Pfd::nstats);
      return pfd;
    }

    /// Write a PRESTO prepfold .pfd file in native byte order.
    inline void writepfd(const fs::path& path, const Pfd& pfd) {
      priwo::detail::File f(path, "wb");
      const auto npart = static_cast<std::size_t>(pfd.npart);
      const auto nsub = static_cast<std::size_t>(pfd.nsub);
      if (pfd.rawfolds.size() != npart * nsub * static_cast<std::size_t>(pfd.proflen))
        f.fail("rawfolds size does not match npart * nsub * proflen");
      if (pfd.stats.size() != npart * nsub * Pfd::nstats)
        f.fail("stats size does not match npart * nsub * 7");

      auto put_int = [&](std::size_t v) { f.write(static_cast<std::int32_t>(v)); };
      auto put_string = [&](const std::string& s) {
        put_int(s.size());
        f.write_bytes(s.data(), s.size());
      };
      auto put_position = [&](const Position& p) {
        f.write(p.pow);
        f.write(0.0f);  // struct padding
        f.write(p.p1);
        f.write(p.p2);
        f.write(p.p3);
      };
      auto put_fixed = [&](const std::string& s) {
        char buf[16] = {};
        std::memcpy(buf, s.data(), std::min(s.size(), sizeof(buf)));
        f.write_bytes(buf, sizeof(buf));
      };

      put_int(pfd.dms.size());
      put_int(pfd.periods.size());
      put_int(pfd.pdots.size());
      f.write(static_cast<std::int32_t>(pfd.nsub));
      f.write(static_cast<std::int32_t>(pfd.npart));
      f.write(static_cast<std::int32_t>(pfd.proflen));
      f.write(static_cast<std::int32_t>(pfd.numchan));
      f.write(static_cast<std::int32_t>(pfd.pstep));
      f.write(static_cast<std::int32_t>(pfd.pdstep));
      f.write(static_cast<std::int32_t>(pfd.dmstep));
      f.write(static_cast<std::int32_t>(pfd.ndmfact));
      f.write(static_cast<std::int32_t>(pfd.npfact));
      put_string(pfd.filenm);
      put_string(pfd.candnm);
      put_string(pfd.telescope);
      put_string(pfd.pgdev);
      // An unknown position is written in the old layout, without the strings.
      if (!(pfd.rastr == "Unknown" && pfd.decstr == "Unknown")) {
        if (!detail::is_position_string(pfd.rastr.c_str(), pfd.rastr.size()) ||
            !detail::is_position_string(pfd.decstr.c_str(), pfd.decstr.size()) ||
            pfd.rastr.size() > 16 || pfd.decstr.size() > 16)
          f.fail("rastr/decstr must be up to 16 characters of digits, ':', '.' and '-'");
        put_fixed(pfd.rastr);
        put_fixed(pfd.decstr);
      }
      for (double v : {pfd.dt, pfd.startT, pfd.endT, pfd.tepoch, pfd.bepoch, pfd.avgvoverc,
                       pfd.lofreq, pfd.chan_wid, pfd.bestdm})
        f.write(v);
      put_position(pfd.topo);
      put_position(pfd.bary);
      put_position(pfd.fold);
      for (double v : {pfd.orb.p, pfd.orb.e, pfd.orb.x, pfd.orb.w, pfd.orb.t, pfd.orb.pd, pfd.orb.wd})
        f.write(v);
      f.write_n(pfd.dms.data(), pfd.dms.size());
      f.write_n(pfd.periods.data(), pfd.periods.size());
      f.write_n(pfd.pdots.data(), pfd.pdots.size());
      f.write_n(pfd.rawfolds.data(), pfd.rawfolds.size());
      f.write_n(pfd.stats.data(), pfd.stats.size());
    }

  }  // namespace presto
}  // namespace priwo
