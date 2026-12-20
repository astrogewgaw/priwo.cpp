#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "priwo/detail/io.h"
#include "priwo/detail/text.h"

namespace priwo {
  namespace presto {

    /// The telescope name PRESTO uses for artificial data; such .inf files
    /// skip the observation fields and the EM band section.
    inline constexpr const char* fake_telescope = "None (Artificial Data Set)";

    /// A PRESTO .inf metadata file, as read and written by PRESTO's
    /// src/ioinf.c. Which of the band-specific fields are meaningful depends
    /// on `band`: Radio, X-ray/Gamma, or anything else (IR, Optical, UV).
    /// Writing a file that PRESTO wrote reproduces it byte for byte.
    struct Inf {
      std::string name;       ///< Data file name without suffix
      std::string telescope;  ///< Telescope used
      // Not present for artificial data (telescope == fake_telescope).
      std::string instrument;  ///< Instrument used
      std::string object;      ///< Object being observed
      std::string ra;          ///< J2000 right ascension, hh:mm:ss.ssss
      std::string dec;         ///< J2000 declination, dd:mm:ss.ssss
      std::string observer;    ///< Data observed by
      std::int64_t mjd_i = 0;  ///< Epoch of observation (MJD), integer part
      double mjd_f = 0.0;      ///< Epoch of observation (MJD), fractional part
      bool bary = false;       ///< Barycentred?

      std::uint64_t N = 0;  ///< Number of bins in the time series
      double dt = 0.0;      ///< Width of each time series bin (s)
      /// On/off bin pairs, if the data have breaks; empty otherwise.
      std::vector<std::pair<std::uint64_t, std::uint64_t>> onoff;

      std::string band;  ///< Radio, IR, Optical, UV, X-ray or Gamma; empty if artificial
      double fov = 0.0;  ///< Beam diameter / field-of-view diameter (arcsec)
      // Radio
      double dm = 0.0;            ///< Dispersion measure (pc cm^-3)
      double freq = 0.0;          ///< Central frequency of the lowest channel (MHz)
      double freqband = 0.0;      ///< Total bandwidth (MHz)
      std::int64_t num_chan = 0;  ///< Number of channels
      double chan_wid = 0.0;      ///< Channel bandwidth (MHz)
      // X-ray, Gamma
      double energy = 0.0;      ///< Central energy (keV)
      double energyband = 0.0;  ///< Energy bandpass (keV)
      // IR, Optical, UV
      std::string filt;       ///< Photometric filter
      double wavelen = 0.0;   ///< Central wavelength (nm)
      double waveband = 0.0;  ///< Bandpass (nm)

      std::string analyzer;  ///< Data analyzed by
      /// Notes, verbatim: lines after the first keep their indentation.
      std::string notes;

      /// Write the pre-2014 labels "(1=yes, 0=no)" and "(Mhz)". Set when
      /// reading a file that uses them.
      bool legacy_labels = false;
      /// Lines end in "\r\n". Set when reading a file that uses them.
      bool crlf = false;

      bool is_fake() const { return telescope == fake_telescope; }
      bool has_breaks() const { return !onoff.empty(); }
      Mjd mjd() const { return Mjd::make(mjd_i, mjd_f); }
    };

    namespace detail {
      inline constexpr const char* notes_label = "Any additional notes:";

      inline std::string modern_label(const std::string& label, bool& legacy) {
        std::string m = label;
        auto replace = [&](const std::string& from, const std::string& to) {
          const auto at = m.find(from);
          if (at != std::string::npos) {
            m.replace(at, from.size(), to);
            legacy = true;
          }
        };
        replace("(1=yes, 0=no)", "(1 yes, 0 no)");
        replace("(Mhz)", "(MHz)");
        return m;
      }

      inline double number(const fs::path& path, const std::string& value,
                           const std::string& label) {
        const auto v = priwo::detail::parse_double(value);
        if (!v) throw Error(path, "'" + value + "' is not a number (" + label + ")");
        return *v;
      }

      inline std::int64_t integer(const fs::path& path, const std::string& value,
                                  const std::string& label) {
        const auto v = priwo::detail::parse_int(value);
        if (!v) throw Error(path, "'" + value + "' is not an integer (" + label + ")");
        return *v;
      }

      inline Inf parse_inf(const fs::path& path, const std::string& raw) {
        Inf inf;
        inf.crlf = raw.find("\r\n") != std::string::npos;
        const std::string text = inf.crlf ? priwo::detail::from_crlf(raw) : raw;
        const auto notes_at = text.find(std::string(" ") + notes_label);
        if (notes_at == std::string::npos)
          throw Error(path, std::string("no '") + notes_label + "' line");
        bool seen_mjd = false;
        std::string band;
        std::vector<std::pair<std::string, std::string>> rest;  // Band fields.
        priwo::detail::LineStyle style;
        for (const auto& line : priwo::detail::split_lines(text.substr(0, notes_at), style)) {
          if (priwo::detail::trim(line).empty()) continue;
          std::size_t at = 40;
          if (line.size() <= 40 || line[40] != '=') {
            at = line.rfind('=');
            if (at == std::string::npos) throw Error(path, "no '=' in line '" + line + "'");
          }
          const std::string label
              = modern_label(priwo::detail::trim(line.substr(0, at)), inf.legacy_labels);
          std::string value = priwo::detail::trim(line.substr(at + 1));
          if (value.empty()) value = "Unknown";
          if (label == "Data file name without suffix") {
            inf.name = value;
          } else if (label == "Telescope used") {
            inf.telescope = value;
          } else if (label == "Instrument used") {
            inf.instrument = value;
          } else if (label == "Object being observed") {
            inf.object = value;
          } else if (label == "J2000 Right Ascension (hh:mm:ss.ssss)") {
            inf.ra = value;
          } else if (label == "J2000 Declination     (dd:mm:ss.ssss)") {
            inf.dec = value;
          } else if (label == "Data observed by") {
            inf.observer = value;
          } else if (label == "Epoch of observation (MJD)") {
            const auto dot = value.find('.');
            if (dot == std::string::npos) throw Error(path, "cannot parse MJD '" + value + "'");
            inf.mjd_i = integer(path, value.substr(0, dot), label);
            inf.mjd_f = number(path, "0." + value.substr(dot + 1), label);
            seen_mjd = true;
          } else if (label == "Barycentered?           (1 yes, 0 no)") {
            inf.bary = integer(path, value, label) != 0;
          } else if (label == "Number of bins in the time series") {
            inf.N = static_cast<std::uint64_t>(number(path, value, label));
          } else if (label == "Width of each time series bin (sec)") {
            inf.dt = number(path, value, label);
          } else if (label == "Any breaks in the data? (1 yes, 0 no)") {
            // Follows from the on/off pairs.
          } else if (label.rfind("On/Off bin pair", 0) == 0) {
            const auto comma = value.find(',');
            if (comma == std::string::npos)
              throw Error(path, "cannot parse on/off pair '" + value + "'");
            inf.onoff.emplace_back(
                static_cast<std::uint64_t>(number(path, value.substr(0, comma), label)),
                static_cast<std::uint64_t>(number(path, value.substr(comma + 1), label)));
          } else if (label == "Type of observation (EM band)") {
            band = value;
          } else if (label == "Data analyzed by") {
            inf.analyzer = value;
          } else {
            rest.emplace_back(label, value);
          }
        }
        if (!inf.is_fake() && !seen_mjd) throw Error(path, "no epoch (MJD)");
        auto take = [&](const std::string& label) {
          for (auto it = rest.begin(); it != rest.end(); ++it) {
            if (it->first == label) {
              std::string value = it->second;
              rest.erase(it);
              return value;
            }
          }
          throw Error(path, "missing '" + label + "'");
        };
        inf.band = band;
        if (band == "Radio") {
          inf.fov = number(path, take("Beam diameter (arcsec)"), "fov");
          inf.dm = number(path, take("Dispersion measure (cm-3 pc)"), "dm");
          inf.freq = number(path, take("Central freq of low channel (MHz)"), "freq");
          inf.freqband = number(path, take("Total bandwidth (MHz)"), "freqband");
          inf.num_chan = integer(path, take("Number of channels"), "num_chan");
          inf.chan_wid = number(path, take("Channel bandwidth (MHz)"), "chan_wid");
        } else if (band == "X-ray" || band == "Gamma") {
          inf.fov = number(path, take("Field-of-view diameter (arcsec)"), "fov");
          inf.energy = number(path, take("Central energy (kev)"), "energy");
          inf.energyband = number(path, take("Energy bandpass (kev)"), "energyband");
        } else if (!band.empty()) {
          inf.filt = take("Photometric filter used");
          inf.fov = number(path, take("Field-of-view diameter (arcsec)"), "fov");
          inf.wavelen = number(path, take("Central wavelength (nm)"), "wavelen");
          inf.waveband = number(path, take("Bandpass (nm)"), "waveband");
        }
        if (!rest.empty()) throw Error(path, "unknown label '" + rest.front().first + "'");
        // PRESTO writes "    %s\n\n" after the notes label.
        std::string notes = text.substr(notes_at);
        const auto newline = notes.find('\n');
        notes = newline == std::string::npos ? std::string() : notes.substr(newline + 1);
        if (notes.rfind("    ", 0) == 0) notes.erase(0, 4);
        if (notes.size() >= 2 && notes.compare(notes.size() - 2, 2, "\n\n") == 0)
          notes.erase(notes.size() - 2);
        inf.notes = notes;
        return inf;
      }

      inline std::string format_inf(const fs::path& path, const Inf& inf) {
        using priwo::detail::format;
        std::string s;
        auto line = [&](const std::string& label, const std::string& value) {
          s += format(" %-39s=  ", label.c_str()) + value + "\n";
        };
        const std::string yn = inf.legacy_labels ? "(1=yes, 0=no)" : "(1 yes, 0 no)";
        const std::string mhz = inf.legacy_labels ? "Mhz" : "MHz";
        line("Data file name without suffix", inf.name);
        line("Telescope used", inf.telescope);
        if (!inf.is_fake()) {
          line("Instrument used", inf.instrument);
          line("Object being observed", inf.object);
          line("J2000 Right Ascension (hh:mm:ss.ssss)", inf.ra);
          line("J2000 Declination     (dd:mm:ss.ssss)", inf.dec);
          line("Data observed by", inf.observer);
          // PRESTO prints mjd_f with "%.15f" and keeps the digits after the point.
          const std::string f = format("%.15f", inf.mjd_f);
          line("Epoch of observation (MJD)", std::to_string(inf.mjd_i) + f.substr(f.find('.')));
          line("Barycentered?           " + yn, inf.bary ? "1" : "0");
        }
        line("Number of bins in the time series",
             format("%-11llu", static_cast<unsigned long long>(inf.N)));
        line("Width of each time series bin (sec)", format("%.15g", inf.dt));
        line("Any breaks in the data? " + yn, inf.onoff.empty() ? "0" : "1");
        for (std::size_t i = 0; i < inf.onoff.size(); ++i)
          line(format("On/Off bin pair #%3zu", i + 1),
               format("%-11llu, %-11llu", static_cast<unsigned long long>(inf.onoff[i].first),
                      static_cast<unsigned long long>(inf.onoff[i].second)));
        if (!inf.is_fake()) {
          if (inf.band.empty()) throw Error(path, "missing band");
          line("Type of observation (EM band)", inf.band);
          if (inf.band == "Radio") {
            line("Beam diameter (arcsec)", format("%.0f", inf.fov));
            line("Dispersion measure (cm-3 pc)", format("%.12g", inf.dm));
            line("Central freq of low channel (" + mhz + ")", format("%.12g", inf.freq));
            line("Total bandwidth (" + mhz + ")", format("%.12g", inf.freqband));
            line("Number of channels", std::to_string(inf.num_chan));
            line("Channel bandwidth (" + mhz + ")", format("%.12g", inf.chan_wid));
          } else if (inf.band == "X-ray" || inf.band == "Gamma") {
            line("Field-of-view diameter (arcsec)", format("%.2f", inf.fov));
            line("Central energy (kev)", format("%.1f", inf.energy));
            line("Energy bandpass (kev)", format("%.1f", inf.energyband));
          } else {
            line("Photometric filter used", inf.filt);
            line("Field-of-view diameter (arcsec)", format("%.2f", inf.fov));
            line("Central wavelength (nm)", format("%.1f", inf.wavelen));
            line("Bandpass (nm)", format("%.1f", inf.waveband));
          }
        }
        line("Data analyzed by", inf.analyzer);
        s += std::string(" ") + notes_label + "\n    " + inf.notes + "\n\n";
        return inf.crlf ? priwo::detail::to_crlf(s) : s;
      }
    }  // namespace detail

    /// Read a PRESTO .inf file.
    inline Inf readinf(const fs::path& path) {
      return detail::parse_inf(path, priwo::detail::read_file(path));
    }

    /// Write a PRESTO .inf file, as PRESTO's writeinf does. The file is
    /// written atomically.
    inline void writeinf(const fs::path& path, const Inf& inf) {
      priwo::detail::write_file(path, detail::format_inf(path, inf));
    }

  }  // namespace presto
}  // namespace priwo
