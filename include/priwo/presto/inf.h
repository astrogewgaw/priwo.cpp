#pragma once

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "priwo/detail/io.h"

namespace priwo {
  namespace presto {

    /// A sexagesimal angle: hours or degrees, minutes, seconds. For a
    /// negative angle with zero degrees (e.g. -00:00:01), the minutes and
    /// seconds carry the sign, as in PRESTO.
    struct Sexagesimal {
      int hd = 0;
      int m = 0;
      double s = 0.0;
      bool operator==(const Sexagesimal& o) const { return hd == o.hd && m == o.m && s == o.s; }
    };

    /// The telescope name PRESTO uses for artificial data; such .inf files
    /// skip the observation fields.
    inline constexpr const char* fake_telescope = "None (Artificial Data Set)";

    /// A PRESTO .inf metadata file. Which of the band-specific fields are
    /// meaningful depends on `band`: Radio, X-ray/Gamma, or IR/Optical/UV.
    struct Inf {
      std::string name;       ///< Data file name without suffix
      std::string telescope;  ///< Telescope used

      // Not present for artificial data (telescope == fake_telescope).
      std::string instrument;  ///< Instrument used
      std::string object;      ///< Object being observed
      Sexagesimal ra;          ///< J2000 right ascension
      Sexagesimal dec;         ///< J2000 declination
      std::string observer;    ///< Data observed by
      int mjd_i = 0;           ///< Epoch of observation (MJD), integer part
      double mjd_f = 0.0;      ///< Epoch of observation (MJD), fractional part
      bool bary = false;       ///< Barycentred?

      double N = 0.0;   ///< Number of bins in the time series
      double dt = 0.0;  ///< Width of each time series bin (s)

      /// Bin-number pairs where the observation is "on". Without breaks in
      /// the data there is a single pair {0, N - 1}.
      std::vector<std::pair<double, double>> onoff;

      std::string band;  ///< Radio, IR, Optical, UV, X-ray or Gamma

      double fov = 0.0;  ///< Beam diameter / field-of-view diameter (arcsec)

      // Radio
      double dm = 0.0;        ///< Dispersion measure (pc cm^-3)
      double freq = 0.0;      ///< Central frequency of the lowest channel (MHz)
      double freqband = 0.0;  ///< Total bandwidth (MHz)
      int num_chan = 0;       ///< Number of channels
      double chan_wid = 0.0;  ///< Channel bandwidth (MHz)

      // X-ray, Gamma
      double energy = 0.0;      ///< Central energy (keV)
      double energyband = 0.0;  ///< Energy bandpass (keV)

      // IR, Optical, UV
      std::string filt;       ///< Photometric filter
      double wavelen = 0.0;   ///< Central wavelength (nm)
      double waveband = 0.0;  ///< Bandpass (nm)

      std::string analyzer;  ///< Data analyzed by
      std::string notes;     ///< Additional notes: lines stripped, blank lines dropped

      bool is_fake() const { return telescope == fake_telescope; }
      bool has_breaks() const { return onoff.size() > 1; }
    };

    namespace detail {

      /// Read the value of the next "key = value" line.
      inline std::string getval(priwo::detail::File& f, const char* key) {
        std::string line;
        if (!f.getline(line)) f.fail(std::string("reached EOF while looking for '") + key + "'");
        if (priwo::detail::trim(line).empty())
          f.fail(std::string("found blank line while looking for '") + key + "'");
        std::size_t eq;
        if (line.size() > 40 && line[40] == '=')
          eq = 40;
        else if ((eq = line.rfind('=')) == std::string::npos)
          f.fail(std::string("no '=' separating key and value for '") + key + "'");
        std::string val = priwo::detail::trim(line.substr(eq + 1));
        return val.empty() ? "Unknown" : val;
      }

      inline Sexagesimal str2radec(const priwo::detail::File& f, const std::string& s) {
        Sexagesimal a;
        const char* p = s.c_str();
        if (!priwo::detail::scan_int(p, a.hd) || !priwo::detail::scan_char(p, ':') ||
            !priwo::detail::scan_int(p, a.m) || !priwo::detail::scan_char(p, ':') ||
            !priwo::detail::scan_double(p, a.s))
          f.fail("cannot parse '" + s + "' as RA or Dec");
        if (!s.empty() && s[0] == '-' && a.hd == 0) {
          a.m = -a.m;
          a.s = -a.s;
        }
        return a;
      }

      inline std::string radec2str(const Sexagesimal& a) {
        const bool neg = a.hd == 0 && (a.m < 0 || a.s < 0.0);
        return std::string(neg ? "-" : "") +
               priwo::detail::format("%.2d:%.2d:%07.4f", a.hd, std::abs(a.m), std::fabs(a.s));
      }

      inline std::pair<double, double> str2onoff(const priwo::detail::File& f,
                                                 const std::string& s) {
        const char* p = s.c_str();
        char* end = nullptr;
        const double on = std::strtod(p, &end);
        if (end == p) f.fail("cannot parse on/off pair '" + s + "'");
        p = end;
        while (*p == ' ' || *p == ',' || *p == '\t') ++p;
        const double off = std::strtod(p, &end);
        if (end == p) f.fail("cannot parse on/off pair '" + s + "'");
        return {on, off};
      }

      inline bool is_radio(const std::string& band) { return band == "Radio"; }
      inline bool is_high_energy(const std::string& band) {
        return band == "X-ray" || band == "Gamma";
      }

    }  // namespace detail

    /// Read a PRESTO .inf file.
    inline Inf readinf(const fs::path& path) {
      using priwo::detail::to_double;
      using priwo::detail::to_long;
      priwo::detail::File f(path, "rb");
      Inf inf;

      inf.name = detail::getval(f, "name");
      inf.telescope = detail::getval(f, "telescope");

      if (!inf.is_fake()) {
        inf.instrument = detail::getval(f, "instrument");
        inf.object = detail::getval(f, "object");
        inf.ra = detail::str2radec(f, detail::getval(f, "RA"));
        inf.dec = detail::str2radec(f, detail::getval(f, "Dec"));
        inf.observer = detail::getval(f, "observer");
        const std::string mjd = detail::getval(f, "MJD");
        const auto dot = mjd.find('.');
        inf.mjd_i = static_cast<int>(to_long(mjd.substr(0, dot), "MJD"));
        inf.mjd_f = dot == std::string::npos ? 0.0 : to_double("0" + mjd.substr(dot), "MJD");
        inf.bary = to_long(detail::getval(f, "bary"), "bary") != 0;
      } else {
        inf.object = "fake pulsar";
      }

      inf.N = to_double(detail::getval(f, "N"), "N");
      inf.dt = to_double(detail::getval(f, "dt"), "dt");
      const bool breaks = to_long(detail::getval(f, "breaks"), "breaks") != 0;
      if (breaks) {
        do {
          inf.onoff.push_back(detail::str2onoff(f, detail::getval(f, "on/off pair")));
        } while (inf.onoff.back().second < inf.N - 1);
      } else {
        inf.onoff.emplace_back(0.0, inf.N - 1);
      }

      if (!inf.is_fake()) {
        inf.band = detail::getval(f, "band");
        if (detail::is_radio(inf.band)) {
          inf.fov = to_double(detail::getval(f, "fov"), "fov");
          inf.dm = to_double(detail::getval(f, "dm"), "dm");
          inf.freq = to_double(detail::getval(f, "freq"), "freq");
          inf.freqband = to_double(detail::getval(f, "freqband"), "freqband");
          inf.num_chan = static_cast<int>(to_long(detail::getval(f, "num_chan"), "num_chan"));
          inf.chan_wid = to_double(detail::getval(f, "chan_wid"), "chan_wid");
        } else if (detail::is_high_energy(inf.band)) {
          inf.fov = to_double(detail::getval(f, "fov"), "fov");
          inf.energy = to_double(detail::getval(f, "energy"), "energy");
          inf.energyband = to_double(detail::getval(f, "energyband"), "energyband");
        } else {
          inf.filt = detail::getval(f, "filt");
          inf.fov = to_double(detail::getval(f, "fov"), "fov");
          inf.wavelen = to_double(detail::getval(f, "wavelen"), "wavelen");
          inf.waveband = to_double(detail::getval(f, "waveband"), "waveband");
        }
      }
      inf.analyzer = detail::getval(f, "analyzer");

      // "Any additional notes:" followed by free text up to EOF. Each line
      // is stripped and blank lines are dropped.
      std::string line, notes;
      f.getline(line);
      while (f.getline(line)) {
        line = priwo::detail::trim(line);
        if (line.empty()) continue;
        if (!notes.empty()) notes += '\n';
        notes += line;
      }
      inf.notes = notes;
      return inf;
    }

    /// Write a PRESTO .inf file (in the layout PRESTO's writeinf uses).
    inline void writeinf(const fs::path& path, const Inf& inf) {
      priwo::detail::File f(path, "wb");
      f.printf(" Data file name without suffix          =  %s\n", inf.name.c_str());
      f.printf(" Telescope used                         =  %s\n", inf.telescope.c_str());
      if (!inf.is_fake()) {
        f.printf(" Instrument used                        =  %s\n", inf.instrument.c_str());
        f.printf(" Object being observed                  =  %s\n", inf.object.c_str());
        f.printf(" J2000 Right Ascension (hh:mm:ss.ssss)  =  %s\n",
                 detail::radec2str(inf.ra).c_str());
        f.printf(" J2000 Declination     (dd:mm:ss.ssss)  =  %s\n",
                 detail::radec2str(inf.dec).c_str());
        f.printf(" Data observed by                       =  %s\n", inf.observer.c_str());
        std::string frac = priwo::detail::format("%.15f", inf.mjd_f);
        frac = frac.substr(frac.find('.') + 1);
        f.printf(" Epoch of observation (MJD)             =  %d.%s\n", inf.mjd_i, frac.c_str());
        f.printf(" Barycentered?           (1 yes, 0 no)  =  %d\n", inf.bary ? 1 : 0);
      }
      f.printf(" Number of bins in the time series      =  %-11.0f\n", inf.N);
      f.printf(" Width of each time series bin (sec)    =  %.15g\n", inf.dt);
      f.printf(" Any breaks in the data? (1 yes, 0 no)  =  %d\n", inf.has_breaks() ? 1 : 0);
      if (inf.has_breaks()) {
        for (std::size_t i = 0; i < inf.onoff.size(); ++i)
          f.printf(" On/Off bin pair #%3zu                   =  %-11.0f, %-11.0f\n", i + 1,
                   inf.onoff[i].first, inf.onoff[i].second);
      }
      if (!inf.is_fake()) {
        f.printf(" Type of observation (EM band)          =  %s\n", inf.band.c_str());
        if (detail::is_radio(inf.band)) {
          f.printf(" Beam diameter (arcsec)                 =  %.0f\n", inf.fov);
          f.printf(" Dispersion measure (cm-3 pc)           =  %.12g\n", inf.dm);
          f.printf(" Central freq of low channel (MHz)      =  %.12g\n", inf.freq);
          f.printf(" Total bandwidth (MHz)                  =  %.12g\n", inf.freqband);
          f.printf(" Number of channels                     =  %d\n", inf.num_chan);
          f.printf(" Channel bandwidth (MHz)                =  %.12g\n", inf.chan_wid);
        } else if (detail::is_high_energy(inf.band)) {
          f.printf(" Field-of-view diameter (arcsec)        =  %.2f\n", inf.fov);
          f.printf(" Central energy (kev)                   =  %.1f\n", inf.energy);
          f.printf(" Energy bandpass (kev)                  =  %.1f\n", inf.energyband);
        } else {
          f.printf(" Photometric filter used                =  %s\n", inf.filt.c_str());
          f.printf(" Field-of-view diameter (arcsec)        =  %.2f\n", inf.fov);
          f.printf(" Central wavelength (nm)                =  %.1f\n", inf.wavelen);
          f.printf(" Bandpass (nm)                          =  %.1f\n", inf.waveband);
        }
      }
      f.printf(" Data analyzed by                       =  %s\n", inf.analyzer.c_str());
      f.printf(" Any additional notes:\n");
      std::size_t start = 0;
      while (true) {
        const auto end = inf.notes.find('\n', start);
        f.printf("    %s\n", inf.notes.substr(start, end - start).c_str());
        if (end == std::string::npos) break;
        start = end + 1;
      }
      f.printf("\n");
    }

  }  // namespace presto
}  // namespace priwo
