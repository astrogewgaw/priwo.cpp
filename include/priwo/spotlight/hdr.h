#pragma once

// SPOTLIGHT beam headers: "key = value" lines like the GMRT ASCII header,
// followed by beam coordinates on lines that start with a space or '#'.
//
// Reading gives a Record, with every beam in "beams" and the last one in
// "coords". Frequencies are in MHz, and the derived fields fl, fh and istdatetime
// are added; df loses its sign, which fl and fh keep. Writing takes a Header, and
// gives the format of SPOTLIGHT's own tool, Dump_multi-beam_FRB_SHM.

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "priwo/detail/io.h"
#include "priwo/gmrt/hdr.h"
#include "priwo/record.h"

namespace priwo::spotlight {

  /// Parse the text of a SPOTLIGHT beam header.
  inline Record parse_hdr(const std::string& text) {
    const std::string what = "SPOTLIGHT header";
    std::vector<std::string> extras;
    Record h = gmrt::detail::parse_equals(text, gmrt::detail::spotlight_fields(), what, extras);
    gmrt::detail::require(h, what);
    gmrt::detail::require_str(h, "istdate", what);
    gmrt::detail::require_str(h, "isttime", what);
    if (!h.i64("nbeams")) throw Error(what + ": missing 'nbeams'");
    for (const char* name : {"f0", "df"}) {
      const auto hertz = h.f64(name);
      if (!hertz) throw Error(what + ": wrong type for '" + name + "'");
      h.set(name, *hertz / 1e6);
    }
    gmrt::detail::add_band(h);
    // The beam coordinates follow two extra lines.
    std::vector<Coords> beams;
    for (std::size_t i = 2; i < extras.size(); ++i) {
      const auto fields = priwo::detail::tokens(extras[i]);
      if (fields.size() != 4) throw Error("coords: invalid beam coordinates '" + extras[i] + "'");
      Coords coords;
      const std::array<const char*, 4> names = {"ra", "dec", "bmidx", "bmsubidx"};
      for (std::size_t j = 0; j < 4; ++j) {
        coords.emplace_back(names[j], gmrt::detail::number(fields[j], names[j]));
      }
      beams.push_back(std::move(coords));
    }
    h.set("coords", beams.empty() ? Coords{} : beams.back());
    h.set("beams", std::move(beams));
    gmrt::detail::add_datetime(h);
    return h;
  }

  inline Record readhdr(const fs::path& path) {
    try {
      return parse_hdr(priwo::detail::read_file(path));
    } catch (const Error& e) {
      throw Error(path, e.what());
    }
  }

  /// One beam's row in the table at the end of a header.
  struct Beam {
    double ra = 0.0;            ///< Radians
    double dec = 0.0;           ///< Radians
    std::int64_t bmidx = 0;     ///< Index among all beams
    std::int64_t bmsubidx = 0;  ///< Host that has the beam
  };

  /// A header to write. The fields are named like those of the Record that
  /// readhdr returns. Frequencies are in MHz; the file has some of them in Hz.
  struct Header {
    std::string fname;                          ///< Name of the header file
    std::int64_t beamid = 0;                    ///< Beam ID
    std::int64_t hostid = 0;                    ///< Host ID
    std::string hostname;                       ///< Host name
    std::string gtaccode;                       ///< GTAC code
    std::string observer;                       ///< Observer
    std::string gtactitle;                      ///< GTAC title
    std::string source;                         ///< Name of the source
    double ra = 0.0;                            ///< Source RA (radians)
    double dec = 0.0;                           ///< Source Dec (radians)
    std::int64_t nf = 0;                        ///< Number of channels
    double bw = 0.0;                            ///< Bandwidth (MHz)
    double f0 = 0.0;                            ///< Frequency of channel 0 (MHz)
    double df = 0.0;                            ///< Channel width (MHz), with its sign
    double dt = 0.0;                            ///< Sampling time (us)
    std::uint32_t mask_x = 0;                   ///< Antenna mask, first polarisation
    std::vector<std::string> ant_x;             ///< Antennas, first polarisation
    std::uint32_t mask_y = 0;                   ///< Antenna mask, second polarisation
    std::vector<std::string> ant_y;             ///< Antennas, second polarisation
    std::string beammode;                       ///< Beam mode: IA, PA or PC
    std::int64_t npol = 1;                      ///< Number of Stokes parameters
    std::int64_t nbits = 8;                     ///< Bits per sample
    std::optional<double> dm;                   ///< Dedispersion DM (pc cm^-3); "NA" if empty
    std::optional<std::int64_t> nbaselines;     ///< PC baselines; "NA" if empty
    std::int64_t nbeams = 0;                    ///< Beams on all hosts
    std::optional<std::int64_t> nbeamsperhost;  ///< Beams on each host; "NA" if empty
    std::vector<Beam> beams;                    ///< The beams in the data file
    std::string istdate;                        ///< Date of the first sample, dd/mm/yyyy
    std::string isttime;                        ///< Time of the first sample, hh:mm:ss.s
  };

  /// The text of a SPOTLIGHT beam header. Throws if a string holds a '=' or a
  /// line break.
  inline std::string format_hdr(const Header& h) {
    const auto integer
        = [](std::optional<std::int64_t> v) { return v ? std::to_string(*v) : std::string("NA"); };
    std::string out;
    gmrt::detail::put_line(out, "Header file", h.fname);
    gmrt::detail::put_line(out, "Beam ID", integer(h.beamid));
    gmrt::detail::put_line(out, "Host ID", integer(h.hostid));
    gmrt::detail::put_line(out, "Host name", h.hostname);
    gmrt::detail::put_line(out, "GTAC code", h.gtaccode);
    gmrt::detail::put_line(out, "Observer", h.observer);
    gmrt::detail::put_line(out, "GTAC title", h.gtactitle);
    gmrt::detail::put_line(out, "Source", h.source);
    gmrt::detail::put_line(out, "Source RA (Rad)", priwo::detail::format("%f", h.ra));
    gmrt::detail::put_line(out, "Source DEC (Rad)", priwo::detail::format("%f", h.dec));
    gmrt::detail::put_line(out, "Channels", integer(h.nf));
    gmrt::detail::put_line(out, "Bandwidth (MHz)", priwo::detail::format("%f", h.bw));
    gmrt::detail::put_line(out, "Frequency Ch. 0  (Hz)", priwo::detail::format("%f", h.f0 * 1e6));
    gmrt::detail::put_line(out, "Channel width (Hz)", priwo::detail::format("%f", h.df * 1e6));
    gmrt::detail::put_line(out, "Sampling time  (uSec)", priwo::detail::format("%.2f", h.dt));
    gmrt::detail::put_line(out, "Antenna mask pol1",
                           priwo::detail::format("0x%x", unsigned{h.mask_x}));
    gmrt::detail::put_line(out, "Antennas pol1", gmrt::detail::name_list(h.ant_x));
    gmrt::detail::put_line(out, "Antenna mask pol2",
                           priwo::detail::format("0x%x", unsigned{h.mask_y}));
    gmrt::detail::put_line(out, "Antennas pol2", gmrt::detail::name_list(h.ant_y));
    gmrt::detail::put_line(out, "Beam mode", h.beammode);
    gmrt::detail::put_line(out, "No. of stokes", integer(h.npol));
    gmrt::detail::put_line(out, "Num bits/sample", integer(h.nbits));
    gmrt::detail::put_line(out, "De-Disperion DM",
                           h.dm ? priwo::detail::format("%f", *h.dm) : "NA");
    out += "## -------------------------------------------------------\n";
    gmrt::detail::put_line(out, "No. of PC Baselines", integer(h.nbaselines));
    // SPOTLIGHT's tool writes a space after this number, and only this one.
    gmrt::detail::put_line(out, "Total No. of Beams", integer(h.nbeams) + " ");
    gmrt::detail::put_line(out, "Total No. of Beams/host", integer(h.nbeamsperhost));
    out += "## -         RA             DEC   BM-Idx   BM-SubIdx\n";
    for (const auto& b : h.beams) {
      out += priwo::detail::format(
          "%15.10f %15.10f      %3lld         %3lld\n", b.ra, b.dec,
          static_cast<long long>(b.bmidx),      // NOLINT(google-runtime-int)
          static_cast<long long>(b.bmsubidx));  // NOLINT(google-runtime-int)
    }
    gmrt::detail::put_line(out, "Date", h.istdate);
    gmrt::detail::put_line(out, "IST Time", h.isttime);
    return out;
  }

  /// Write a SPOTLIGHT beam header. The file is written atomically.
  inline void writehdr(const fs::path& path, const Header& hdr) {
    std::string text;
    try {
      text = format_hdr(hdr);
    } catch (const Error& e) {
      throw Error(path, e.what());
    }
    priwo::detail::write_file(path, text);
  }

  /// Not supported: always throws. Write a Header instead.
  inline void writehdr(const fs::path& path, const Record&) {
    throw Error(path, "a Record cannot be written as a SPOTLIGHT header; use spotlight::Header");
  }

}  // namespace priwo::spotlight
