#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "priwo/detail/io.h"

namespace priwo {
  namespace presto {

    /// A point in (p, p-dot, p-dot-dot) or (f, f-dot, f-dot-dot) space and its
    /// power; PRESTO's `position`. On disk the power is followed by 4 bytes of
    /// struct padding, which are kept so that a file round-trips byte for byte.
    struct Position {
      float pow = 0.0f;
      double p1 = 0.0, p2 = 0.0, p3 = 0.0;
      std::array<unsigned char, 4> pad{};  ///< The struct padding, as read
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

    /// RA and DEC of an older .pfd file without a position.
    inline constexpr const char* unknown_position = "Unknown";

    /// A PRESTO prepfold .pfd file. The byte order is not recorded in the
    /// file; it is detected on reading, and kept in `endian`.
    struct Pfd {
      int nsub = 0;           ///< Number of frequency subbands folded
      int npart = 0;          ///< Number of folds in time over the integration
      int proflen = 0;        ///< Number of bins per profile
      int numchan = 0;        ///< Number of channels for radio data
      int pstep = 0;          ///< Minimum period stepsize in profile phase bins
      int pdstep = 0;         ///< Minimum p-dot stepsize in profile phase bins
      int dmstep = 0;         ///< Minimum DM stepsize in profile phase bins
      int ndmfact = 0;        ///< 2 * ndmfact * proflen + 1 DMs to search
      int npfact = 0;         ///< 2 * npfact * proflen + 1 periods and p-dots to search
      std::string filenm;     ///< Filename of the folded data
      std::string candnm;     ///< String describing the candidate
      std::string telescope;  ///< Telescope where the observation took place
      std::string pgdev;      ///< PGPLOT device to use
      /// J2000 RA, hh:mm:ss.ssss (at most 16 bytes); "Unknown" for an older
      /// file without a position. With both rastr and decstr "Unknown", the
      /// file is written in the older layout.
      std::string rastr = unknown_position;
      std::string decstr = unknown_position;  ///< J2000 Dec, dd:mm:ss.ssss
      double dt = 0.0;                        ///< Sampling interval of the data
      double startT = 0.0;                    ///< Fraction of the observation where folding starts
      double endT = 0.0;                      ///< Fraction of the observation where folding stops
      double tepoch = 0.0;                    ///< Topocentric epoch (MJD)
      double bepoch = 0.0;                    ///< Barycentric epoch (MJD)
      double avgvoverc = 0.0;                 ///< Average topocentric velocity
      double lofreq = 0.0;                    ///< Centre of the lowest radio channel (MHz)
      double chan_wid = 0.0;                  ///< Width of each radio channel (MHz)
      double bestdm = 0.0;                    ///< Best DM
      Position topo;                          ///< Best topocentric p, pd and pdd
      Position bary;                          ///< Best barycentric p, pd and pdd
      Position fold;                          ///< f, fd and fdd used to fold the data
      Orbit orb;                              ///< Orbital parameters used in the fold
      std::vector<double> dms;                ///< DM trials
      std::vector<double> periods;            ///< Period trials
      std::vector<double> pdots;              ///< P-dot trials
      std::vector<double> rawfolds;           ///< Profiles, npart x nsub x proflen
      std::vector<double> stats;              ///< Fold statistics, npart x nsub x 7
      Endian endian = Endian::little;         ///< Byte order
      /// The 16 bytes of RA and DEC as read, written back if rastr and decstr
      /// are unchanged.
      std::array<char, 16> raw_ra{}, raw_dec{};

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
      /// Whether `s` can be a PRESTO position string: digits, ':', '.', '-'
      /// and NUL only (as PRESTO's read_prepfoldinfo checks).
      inline bool is_position_string(const char* s, std::size_t n) {
        for (std::size_t i = 0; i < n; ++i) {
          const char c = s[i];
          if (!(c >= '0' && c <= '9') && c != ':' && c != '.' && c != '-' && c != '\0')
            return false;
        }
        return true;
      }

      inline std::string raw_text(const std::array<char, 16>& raw) {
        const void* nul = std::memchr(raw.data(), '\0', raw.size());
        const std::size_t n
            = nul ? static_cast<std::size_t>(static_cast<const char*>(nul) - raw.data())
                  : raw.size();
        return std::string(raw.data(), n);
      }

      inline Position read_position(priwo::detail::ByteReader& r) {
        Position p;
        p.pow = r.get<float>();
        std::memcpy(p.pad.data(), r.take(4), 4);
        p.p1 = r.get<double>();
        p.p2 = r.get<double>();
        p.p3 = r.get<double>();
        return p;
      }

      inline void write_position(priwo::detail::ByteWriter& w, const Position& p) {
        w.put(p.pow);
        w.bytes(p.pad.data(), p.pad.size());
        w.put(p.p1);
        w.put(p.p2);
        w.put(p.p3);
      }

      inline std::string read_lpstr(priwo::detail::ByteReader& r, const fs::path& path) {
        const auto len = r.get<std::int32_t>();
        if (len < 0) throw Error(path, "invalid string length in .pfd file");
        return std::string(r.take(static_cast<std::size_t>(len)), static_cast<std::size_t>(len));
      }

      /// The 16 bytes to write for `text`: those it was read from, if unchanged.
      inline std::array<char, 16> encode_position(const fs::path& path, const std::string& text,
                                                  const std::array<char, 16>& raw,
                                                  const char* what) {
        if (raw_text(raw) == text) return raw;
        if (text.size() > 16) throw Error(path, std::string(what) + " is longer than 16 bytes");
        if (!is_position_string(text.c_str(), text.size()))
          throw Error(path, std::string(what) + " must be digits, ':', '.' and '-' only");
        std::array<char, 16> out{};
        std::memcpy(out.data(), text.data(), text.size());
        return out;
      }

      inline Pfd parse_pfd(const fs::path& path, const std::string& bytes) {
        Pfd pfd;
        // PRESTO writes native byte order. Five small counts come first: if
        // they look huge, the file is byte-swapped.
        {
          priwo::detail::ByteReader head(bytes, Endian::little, ".pfd file");
          long long largest = 0;
          for (int i = 0; i < 5; ++i)
            largest
                = std::max(largest, std::llabs(static_cast<long long>(head.get<std::int32_t>())));
          pfd.endian = largest > 100000 ? Endian::big : Endian::little;
        }
        priwo::detail::ByteReader r(bytes, pfd.endian, ".pfd file");
        const auto numdms = r.get<std::int32_t>();
        const auto numperiods = r.get<std::int32_t>();
        const auto numpdots = r.get<std::int32_t>();
        pfd.nsub = r.get<std::int32_t>();
        pfd.npart = r.get<std::int32_t>();
        pfd.proflen = r.get<std::int32_t>();
        pfd.numchan = r.get<std::int32_t>();
        pfd.pstep = r.get<std::int32_t>();
        pfd.pdstep = r.get<std::int32_t>();
        pfd.dmstep = r.get<std::int32_t>();
        pfd.ndmfact = r.get<std::int32_t>();
        pfd.npfact = r.get<std::int32_t>();
        if (numdms < 0 || numperiods < 0 || numpdots < 0 || pfd.nsub < 0 || pfd.npart < 0
            || pfd.proflen < 0)
          throw Error(path, "invalid dimensions in .pfd file");
        pfd.filenm = read_lpstr(r, path);
        pfd.candnm = read_lpstr(r, path);
        pfd.telescope = read_lpstr(r, path);
        pfd.pgdev = read_lpstr(r, path);
        // Older .pfd files have no RA/DEC strings: there, these 16 bytes are
        // already dt and startT.
        std::array<char, 16> first{};
        std::memcpy(first.data(), r.take(16), 16);
        if (is_position_string(first.data(), first.size())) {
          pfd.raw_ra = first;
          std::memcpy(pfd.raw_dec.data(), r.take(16), 16);
          pfd.rastr = raw_text(pfd.raw_ra);
          pfd.decstr = raw_text(pfd.raw_dec);
          pfd.dt = r.get<double>();
          pfd.startT = r.get<double>();
        } else {
          const std::string old(first.data(), first.size());
          priwo::detail::ByteReader b(old, pfd.endian, ".pfd file");
          pfd.dt = b.get<double>();
          pfd.startT = b.get<double>();
        }
        pfd.endT = r.get<double>();
        pfd.tepoch = r.get<double>();
        pfd.bepoch = r.get<double>();
        pfd.avgvoverc = r.get<double>();
        pfd.lofreq = r.get<double>();
        pfd.chan_wid = r.get<double>();
        pfd.bestdm = r.get<double>();
        pfd.topo = read_position(r);
        pfd.bary = read_position(r);
        pfd.fold = read_position(r);
        pfd.orb.p = r.get<double>();
        pfd.orb.e = r.get<double>();
        pfd.orb.x = r.get<double>();
        pfd.orb.w = r.get<double>();
        pfd.orb.t = r.get<double>();
        pfd.orb.pd = r.get<double>();
        pfd.orb.wd = r.get<double>();
        const auto nprof = static_cast<std::size_t>(pfd.npart) * static_cast<std::size_t>(pfd.nsub);
        pfd.dms = r.get_n<double>(static_cast<std::size_t>(numdms));
        pfd.periods = r.get_n<double>(static_cast<std::size_t>(numperiods));
        pfd.pdots = r.get_n<double>(static_cast<std::size_t>(numpdots));
        pfd.rawfolds = r.get_n<double>(nprof * static_cast<std::size_t>(pfd.proflen));
        pfd.stats = r.get_n<double>(nprof * Pfd::nstats);
        if (r.remaining() != 0)
          throw Error(path, std::to_string(r.remaining()) + " unexpected bytes after the stats");
        return pfd;
      }

      inline std::string pfd_bytes(const fs::path& path, const Pfd& pfd) {
        const auto nprof = static_cast<std::size_t>(pfd.npart) * static_cast<std::size_t>(pfd.nsub);
        if (pfd.rawfolds.size() != nprof * static_cast<std::size_t>(pfd.proflen))
          throw Error(path, "rawfolds size does not match npart * nsub * proflen");
        if (pfd.stats.size() != nprof * Pfd::nstats)
          throw Error(path, "stats size does not match npart * nsub * 7");
        // With no position, the file is written in the older layout.
        const bool has_position
            = !(pfd.rastr == unknown_position && pfd.decstr == unknown_position);
        std::array<char, 16> ra{}, dec{};
        if (has_position) {
          ra = encode_position(path, pfd.rastr, pfd.raw_ra, "rastr");
          dec = encode_position(path, pfd.decstr, pfd.raw_dec, "decstr");
        }
        priwo::detail::ByteWriter w(pfd.endian);
        for (std::size_t n : {pfd.dms.size(), pfd.periods.size(), pfd.pdots.size()})
          w.put(static_cast<std::int32_t>(n));
        for (int v : {pfd.nsub, pfd.npart, pfd.proflen, pfd.numchan, pfd.pstep, pfd.pdstep,
                      pfd.dmstep, pfd.ndmfact, pfd.npfact})
          w.put(static_cast<std::int32_t>(v));
        for (const std::string* s : {&pfd.filenm, &pfd.candnm, &pfd.telescope, &pfd.pgdev})
          w.lpstr(*s);
        if (has_position) {
          w.bytes(ra.data(), ra.size());
          w.bytes(dec.data(), dec.size());
        }
        for (double v : {pfd.dt, pfd.startT, pfd.endT, pfd.tepoch, pfd.bepoch, pfd.avgvoverc,
                         pfd.lofreq, pfd.chan_wid, pfd.bestdm})
          w.put(v);
        write_position(w, pfd.topo);
        write_position(w, pfd.bary);
        write_position(w, pfd.fold);
        for (double v :
             {pfd.orb.p, pfd.orb.e, pfd.orb.x, pfd.orb.w, pfd.orb.t, pfd.orb.pd, pfd.orb.wd})
          w.put(v);
        for (const auto* array : {&pfd.dms, &pfd.periods, &pfd.pdots, &pfd.rawfolds, &pfd.stats})
          for (double v : *array) w.put(v);
        return w.buf;
      }
    }  // namespace detail

    /// Read a PRESTO prepfold .pfd file. Byte-swapped files (written on a
    /// machine of the other endianness) and older files without a position
    /// are detected and handled.
    inline Pfd readpfd(const fs::path& path) {
      return detail::parse_pfd(path, priwo::detail::read_file(path));
    }

    /// Write a PRESTO prepfold .pfd file in pfd.endian byte order. Every
    /// length is checked before anything is written, and the file is written
    /// atomically.
    inline void writepfd(const fs::path& path, const Pfd& pfd) {
      priwo::detail::write_file(path, detail::pfd_bytes(path, pfd));
    }

  }  // namespace presto
}  // namespace priwo
