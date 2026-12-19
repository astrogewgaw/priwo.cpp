#pragma once

#include <cstdio>
#include <optional>
#include <string>
#include <vector>

#include "priwo/detail/io.h"

namespace priwo {
  namespace presto {

    /// Best-fit period and derivatives with their errors. In a .bestprof
    /// file the period is in ms, P' in s/s and P'' in s/s^2.
    struct PeriodFit {
      std::optional<double> p, pd, pdd;
      std::optional<double> p_err, pd_err, pdd_err;
    };

    /// Orbital parameters used for the fold.
    struct OrbitFit {
      std::optional<double> p;  ///< Orbital period (s)
      std::optional<double> x;  ///< Projected semi-major axis, asin(i)/c (s)
      std::optional<double> e;  ///< Eccentricity
      std::optional<double> w;  ///< Longitude of periastron
      std::optional<double> t;  ///< Time of periastron
    };

    /// A PRESTO .bestprof file: prepfold's summary and best profile. Values
    /// written as "N/A" are empty.
    struct Bestprof {
      std::string filenm;              ///< Input file
      std::string candnm;              ///< Candidate
      std::string telescope;           ///< Telescope
      std::optional<double> tepoch;    ///< Topocentric epoch (MJD)
      std::optional<double> bepoch;    ///< Barycentric epoch (MJD)
      double dt = 0.0;                 ///< Sampling time (s)
      double N = 0.0;                  ///< Number of samples folded
      double data_avg = 0.0;           ///< Data mean
      double data_std = 0.0;           ///< Data standard deviation
      int proflen = 0;                 ///< Profile bins
      double prof_avg = 0.0;           ///< Profile mean
      double prof_std = 0.0;           ///< Profile standard deviation
      double redchi = 0.0;             ///< Reduced chi-square
      double chi_prob = 0.0;           ///< Prob(Noise)
      double chi_sig = 0.0;            ///< Significance (sigma) for Prob(Noise)
      std::optional<double> bestdm;    ///< Best DM
      PeriodFit topo;                  ///< Topocentric period fit
      PeriodFit bary;                  ///< Barycentric period fit
      OrbitFit orb;                    ///< Orbit
      std::vector<double> data;        ///< The profile, one value per bin
    };

    namespace detail {

      inline std::optional<double> opt_double(const std::string& v, const std::string& key) {
        if (v == "N/A") return std::nullopt;
        return priwo::detail::to_double(v, key);
      }

      inline void parse_period(const std::string& v, const std::string& key,
                               std::optional<double>& value, std::optional<double>& err) {
        if (v == "N/A") {
          value.reset();
          err.reset();
          return;
        }
        const auto pm = v.find("+/-");
        value = priwo::detail::to_double(v.substr(0, pm), key);
        if (pm == std::string::npos)
          err.reset();
        else
          err = priwo::detail::to_double(v.substr(pm + 3), key);
      }

      inline std::string fmt_opt(const char* fmt, const std::optional<double>& v) {
        return v ? priwo::detail::format(fmt, *v) : std::string("N/A");
      }

      inline std::string fmt_period(const std::optional<double>& v,
                                    const std::optional<double>& err) {
        if (!v) return "N/A";
        std::string s = priwo::detail::format("%-17.15g", *v);
        if (err) s += priwo::detail::format(" +/- %-.3g", *err);
        return s;
      }

    }  // namespace detail

    /// Read a PRESTO .bestprof file.
    inline Bestprof readbestprof(const fs::path& path) {
      using priwo::detail::to_double;
      using priwo::detail::to_long;
      using priwo::detail::trim;
      priwo::detail::File f(path, "rb");
      Bestprof bp;
      std::string line;
      while (f.getline(line)) {
        if (!line.empty() && line[0] == '#') {
          const auto sep = line.find_first_of("=<");
          if (sep == std::string::npos) continue;  // the "####" separator
          const std::string key = trim(line.substr(1, sep - 1));
          const std::string v = trim(line.substr(sep + 1));
          if (key == "Input file")
            bp.filenm = v;
          else if (key == "Candidate")
            bp.candnm = v;
          else if (key == "Telescope")
            bp.telescope = v;
          else if (key == "Epoch_topo")
            bp.tepoch = detail::opt_double(v, key);
          else if (key == "Epoch_bary" || key == "Epoch_bary (MJD)")
            bp.bepoch = detail::opt_double(v, key);
          else if (key == "T_sample")
            bp.dt = to_double(v, key);
          else if (key == "Data Folded")
            bp.N = to_double(v, key);
          else if (key == "Data Avg")
            bp.data_avg = to_double(v, key);
          else if (key == "Data StdDev")
            bp.data_std = to_double(v, key);
          else if (key == "Profile Bins")
            bp.proflen = static_cast<int>(to_long(v, key));
          else if (key == "Profile Avg")
            bp.prof_avg = to_double(v, key);
          else if (key == "Profile StdDev")
            bp.prof_std = to_double(v, key);
          else if (key == "Reduced chi-sqr")
            bp.redchi = to_double(v, key);
          else if (key == "Prob(Noise)") {
            const char* p = v.c_str();
            if (!priwo::detail::scan_double(p, bp.chi_prob) ||
                !priwo::detail::scan_char(p, '(') || !priwo::detail::scan_char(p, '~') ||
                !priwo::detail::scan_double(p, bp.chi_sig))
              f.fail("cannot parse Prob(Noise) value '" + v + "'");
          } else if (key == "Best DM")
            bp.bestdm = detail::opt_double(v, key);
          else if (key == "P_topo (ms)")
            detail::parse_period(v, key, bp.topo.p, bp.topo.p_err);
          else if (key == "P'_topo (s/s)")
            detail::parse_period(v, key, bp.topo.pd, bp.topo.pd_err);
          else if (key == "P''_topo (s/s^2)")
            detail::parse_period(v, key, bp.topo.pdd, bp.topo.pdd_err);
          else if (key == "P_bary (ms)")
            detail::parse_period(v, key, bp.bary.p, bp.bary.p_err);
          else if (key == "P'_bary (s/s)")
            detail::parse_period(v, key, bp.bary.pd, bp.bary.pd_err);
          else if (key == "P''_bary (s/s^2)")
            detail::parse_period(v, key, bp.bary.pdd, bp.bary.pdd_err);
          else if (key == "P_orb (s)")
            bp.orb.p = detail::opt_double(v, key);
          else if (key == "asin(i)/c (s)")
            bp.orb.x = detail::opt_double(v, key);
          else if (key == "eccentricity")
            bp.orb.e = detail::opt_double(v, key);
          else if (key == "w (rad)" || key == "w (deg)")
            bp.orb.w = detail::opt_double(v, key);
          else if (key == "T_peri")
            bp.orb.t = detail::opt_double(v, key);
          // Unknown keys are ignored.
        } else if (!trim(line).empty()) {
          int bin;
          double value;
          const char* p = line.c_str();
          if (!priwo::detail::scan_int(p, bin) || !priwo::detail::scan_double(p, value))
            f.fail("cannot parse profile line '" + line + "'");
          bp.data.push_back(value);
        }
      }
      return bp;
    }

    /// Write a PRESTO .bestprof file (in the layout prepfold uses).
    inline void writebestprof(const fs::path& path, const Bestprof& bp) {
      using detail::fmt_opt;
      using detail::fmt_period;
      priwo::detail::File f(path, "wb");
      f.printf("# Input file       =  %-s\n", bp.filenm.c_str());
      f.printf("# Candidate        =  %-s\n", bp.candnm.c_str());
      f.printf("# Telescope        =  %-s\n", bp.telescope.c_str());
      f.printf("# Epoch_topo       =  %s\n", fmt_opt("%-.12f", bp.tepoch).c_str());
      if (bp.bepoch)
        f.printf("# Epoch_bary (MJD) =  %-.12f\n", *bp.bepoch);
      else
        f.printf("# Epoch_bary       =  N/A\n");
      f.printf("# T_sample         =  %.6g\n", bp.dt);
      f.printf("# Data Folded      =  %-.0f\n", bp.N);
      f.printf("# Data Avg         =  %-17.15g\n", bp.data_avg);
      f.printf("# Data StdDev      =  %-17.15g\n", bp.data_std);
      f.printf("# Profile Bins     =  %d\n", bp.proflen);
      f.printf("# Profile Avg      =  %-17.15g\n", bp.prof_avg);
      f.printf("# Profile StdDev   =  %-17.15g\n", bp.prof_std);
      f.printf("# Reduced chi-sqr  =  %.3f\n", bp.redchi);
      f.printf("# Prob(Noise)      <  %.3g   (~%.1f sigma)\n", bp.chi_prob, bp.chi_sig);
      if (bp.bestdm) f.printf("# Best DM          =  %.3f\n", *bp.bestdm);
      f.printf("# P_topo (ms)      =  %s\n", fmt_period(bp.topo.p, bp.topo.p_err).c_str());
      f.printf("# P'_topo (s/s)    =  %s\n", fmt_period(bp.topo.pd, bp.topo.pd_err).c_str());
      f.printf("# P''_topo (s/s^2) =  %s\n", fmt_period(bp.topo.pdd, bp.topo.pdd_err).c_str());
      f.printf("# P_bary (ms)      =  %s\n", fmt_period(bp.bary.p, bp.bary.p_err).c_str());
      f.printf("# P'_bary (s/s)    =  %s\n", fmt_period(bp.bary.pd, bp.bary.pd_err).c_str());
      f.printf("# P''_bary (s/s^2) =  %s\n", fmt_period(bp.bary.pdd, bp.bary.pdd_err).c_str());
      f.printf("# P_orb (s)        =  %s\n", fmt_opt("%-17.15g", bp.orb.p).c_str());
      f.printf("# asin(i)/c (s)    =  %s\n", fmt_opt("%-17.15g", bp.orb.x).c_str());
      f.printf("# eccentricity     =  %s\n", fmt_opt("%-17.15g", bp.orb.e).c_str());
      f.printf("# w (rad)          =  %s\n", fmt_opt("%-17.15g", bp.orb.w).c_str());
      f.printf("# T_peri           =  %s\n", fmt_opt("%-.12f", bp.orb.t).c_str());
      f.printf("######################################################\n");
      for (std::size_t i = 0; i < bp.data.size(); ++i) f.printf("%4zu  %.7g\n", i, bp.data[i]);
    }

  }  // namespace presto
}  // namespace priwo
