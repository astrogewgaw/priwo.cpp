#pragma once

#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "priwo/detail/io.h"

namespace priwo {
  namespace sigproc {

    /// A SIGPROC header. Every keyword is optional; the keyword set follows
    /// SIGPROC's read_header.c, plus the keywords other tools write. Keywords
    /// absent from the file are empty. The order of the keywords, and the byte
    /// order of the file, are remembered, so reading and writing a header
    /// reproduces it exactly.
    struct Header {
      std::optional<std::string> filename;     ///< Name of the data file
      std::optional<int> telescope_id;         ///< Telescope ID (see telescope_name)
      std::optional<std::string> telescope;    ///< Telescope name
      std::optional<int> machine_id;           ///< Backend ID (see machine_name)
      std::optional<std::string> machine;      ///< Backend name
      std::optional<int> data_type;            ///< 1 = filterbank, 2 = time series
      std::optional<std::string> rawdatafile;  ///< Name of the original data file
      std::optional<std::string> source_name;  ///< Name of the source
      std::optional<int> barycentric;          ///< 1 if barycentred
      std::optional<int> pulsarcentric;        ///< 1 if pulsar-centric
      std::optional<double> az_start;          ///< Starting azimuth (deg)
      std::optional<double> za_start;          ///< Starting zenith angle (deg)
      std::optional<double> src_raj;           ///< Source RA (J2000), hhmmss.s
      std::optional<double> src_dej;           ///< Source Dec (J2000), ddmmss.s
      std::optional<double> tstart;            ///< MJD of the first sample
      std::optional<double> tsamp;             ///< Sampling time (s)
      std::optional<int> nbits;                ///< Bits per sample
      std::optional<int> nsamples;             ///< Number of samples (rarely set)
      std::optional<double> fch1;              ///< Frequency of channel 1 (MHz)
      std::optional<double> foff;              ///< Channel bandwidth (MHz)
      std::optional<double> fchannel;          ///< A channel frequency, outside a table
      std::optional<int> nchans;               ///< Number of channels
      std::optional<int> nifs;                 ///< Number of IFs
      std::optional<double> refdm;             ///< Reference DM (pc cm^-3)
      std::optional<double> flux;              ///< Flux density
      std::optional<double> period;            ///< Folding period (s)
      std::optional<int> nbeams;               ///< Number of beams
      std::optional<int> ibeam;                ///< Beam number
      std::optional<int> hdrlen;               ///< The "hdrlen" keyword
      std::optional<double> pb;                ///< Orbital period
      std::optional<double> ecc;               ///< Orbital eccentricity
      std::optional<double> asini;             ///< Projected semi-major axis
      std::optional<int> orig_hdrlen;          ///< Original header length (bytes)
      std::optional<int> new_hdrlen;           ///< New header length (bytes)
      std::optional<int> sampsize;             ///< Sample size (bytes)
      std::optional<double> bandwidth;         ///< Total bandwidth (MHz)
      std::optional<double> fbottom;           ///< Lowest frequency (MHz)
      std::optional<double> ftop;              ///< Highest frequency (MHz)
      std::optional<std::string> obs_date;     ///< Observation date
      std::optional<std::string> obs_time;     ///< Observation time
      std::optional<bool> signedints;          ///< `signed`: 8/16-bit samples are signed
      std::optional<double> accel;             ///< Acceleration
      std::optional<int> nbins;                ///< Bins per profile (folded data)
      std::optional<std::int64_t> npuls;       ///< Number of pulses (a C long: 8 bytes)
      /// Per-channel frequencies (MHz), written as "fchannel" keywords between
      /// FREQUENCY_START and FREQUENCY_END.
      std::optional<std::vector<double>> frequency_table;

      /// Byte order of the header and data; detected by readhdr.
      Endian endian = Endian::little;

      /// Header length in bytes, i.e. the offset of the first data byte.
      /// Filled in by readhdr; ignored by writehdr.
      std::size_t size = 0;

      /// Keywords in the order they appeared in the file, filled in by
      /// readhdr. writehdr writes present fields in this order first and any
      /// others after them, in the order of the fields above.
      std::vector<std::string> order;
    };

    namespace detail {
      using Member
          = std::variant<std::optional<int> Header::*, std::optional<double> Header::*,
                         std::optional<std::string> Header::*, std::optional<bool> Header::*,
                         std::optional<std::int64_t> Header::*>;

      struct Key {
        std::string_view name;
        Member member;
      };

      inline constexpr std::string_view table_start = "FREQUENCY_START";
      inline constexpr std::string_view table_end = "FREQUENCY_END";

      // Keyword table, in the default write order.
      inline const Key keys[] = {
          {"filename", &Header::filename},
          {"telescope_id", &Header::telescope_id},
          {"telescope", &Header::telescope},
          {"machine_id", &Header::machine_id},
          {"machine", &Header::machine},
          {"data_type", &Header::data_type},
          {"rawdatafile", &Header::rawdatafile},
          {"source_name", &Header::source_name},
          {"barycentric", &Header::barycentric},
          {"pulsarcentric", &Header::pulsarcentric},
          {"az_start", &Header::az_start},
          {"za_start", &Header::za_start},
          {"src_raj", &Header::src_raj},
          {"src_dej", &Header::src_dej},
          {"tstart", &Header::tstart},
          {"tsamp", &Header::tsamp},
          {"nbits", &Header::nbits},
          {"nsamples", &Header::nsamples},
          {"fch1", &Header::fch1},
          {"foff", &Header::foff},
          {"fchannel", &Header::fchannel},
          {"nchans", &Header::nchans},
          {"nifs", &Header::nifs},
          {"refdm", &Header::refdm},
          {"flux", &Header::flux},
          {"period", &Header::period},
          {"nbeams", &Header::nbeams},
          {"ibeam", &Header::ibeam},
          {"hdrlen", &Header::hdrlen},
          {"pb", &Header::pb},
          {"ecc", &Header::ecc},
          {"asini", &Header::asini},
          {"orig_hdrlen", &Header::orig_hdrlen},
          {"new_hdrlen", &Header::new_hdrlen},
          {"sampsize", &Header::sampsize},
          {"bandwidth", &Header::bandwidth},
          {"fbottom", &Header::fbottom},
          {"ftop", &Header::ftop},
          {"obs_date", &Header::obs_date},
          {"obs_time", &Header::obs_time},
          {"signed", &Header::signedints},
          {"accel", &Header::accel},
          {"nbins", &Header::nbins},
          {"npuls", &Header::npuls},
      };

      /// Longest keyword accepted; real keywords are at most 15 bytes.
      constexpr std::int32_t max_key_len = 80;

      template <class... Ts> struct overloaded : Ts... {
        using Ts::operator()...;
      };
      template <class... Ts> overloaded(Ts...) -> overloaded<Ts...>;

      inline const Key* find_key(std::string_view name) {
        for (const auto& k : keys)
          if (k.name == name) return &k;
        return nullptr;
      }

      /// Reads a header from an open stream positioned at its start.
      class HeaderReader {
      public:
        explicit HeaderReader(priwo::detail::File& f) : f_(f) {}

        template <typename T> T get() { return priwo::detail::to_endian(f_.read<T>(), endian); }

        std::string string(std::int32_t max_len) {
          const auto len = get<std::int32_t>();
          if (len < 0 || len > max_len)
            f_.fail("invalid string length " + std::to_string(len) + " in SIGPROC header");
          std::string s(static_cast<std::size_t>(len), '\0');
          f_.read_bytes(s.data(), s.size());
          return s;
        }

        Endian endian = Endian::little;

      private:
        priwo::detail::File& f_;
      };

      /// Read a header from an open stream positioned at its start.
      inline Header readhdr(priwo::detail::File& f) {
        Header hdr;
        // The byte order: the length of "HEADER_START" must read as 12.
        const auto raw = f.read<std::int32_t>();
        if (raw == 12) {
          hdr.endian = priwo::detail::native_endian();
        } else if (priwo::detail::byteswap(raw) == 12) {
          hdr.endian
              = priwo::detail::native_endian() == Endian::little ? Endian::big : Endian::little;
        } else {
          f.fail("not a SIGPROC file (no HEADER_START)");
        }
        char start[12];
        f.read_bytes(start, sizeof(start));
        if (std::string_view(start, sizeof(start)) != "HEADER_START")
          f.fail("not a SIGPROC file (no HEADER_START)");
        HeaderReader r(f);
        r.endian = hdr.endian;
        bool in_table = false;
        while (true) {
          const std::string key = r.string(max_key_len);
          if (key.empty()) f.fail("empty SIGPROC header keyword");
          if (key == "HEADER_END") break;
          if (key == table_start) {
            in_table = true;
            hdr.frequency_table.emplace();
            hdr.order.emplace_back(table_start);
            continue;
          }
          if (key == table_end) {
            in_table = false;
            continue;
          }
          if (key == "fchannel" && in_table) {
            hdr.frequency_table->push_back(r.get<double>());
            continue;
          }
          const Key* match = find_key(key);
          if (!match) f.fail("unknown SIGPROC header keyword '" + key + "'");
          bool seen = false;
          for (const auto& k : hdr.order) seen = seen || k == key;
          if (!seen) hdr.order.push_back(key);
          std::visit(
              overloaded{
                  [&](std::optional<int> Header::* m) { hdr.*m = r.get<std::int32_t>(); },
                  [&](std::optional<double> Header::* m) { hdr.*m = r.get<double>(); },
                  [&](std::optional<std::string> Header::* m) {
                    hdr.*m = r.string(std::numeric_limits<std::int32_t>::max());
                  },
                  [&](std::optional<bool> Header::* m) { hdr.*m = r.get<std::int8_t>() != 0; },
                  [&](std::optional<std::int64_t> Header::* m) { hdr.*m = r.get<std::int64_t>(); },
              },
              match->member);
        }
        hdr.size = static_cast<std::size_t>(f.tell());
        return hdr;
      }

      inline void write_field(priwo::detail::ByteWriter& w, const Header& hdr,
                              std::string_view name) {
        if (name == table_start) {
          if (!hdr.frequency_table) return;
          w.lpstr(std::string(table_start));
          for (double v : *hdr.frequency_table) {
            w.lpstr("fchannel");
            w.put(v);
          }
          w.lpstr(std::string(table_end));
          return;
        }
        const Key* k = find_key(name);
        std::visit(overloaded{
                       [&](std::optional<int> Header::* m) {
                         if (!(hdr.*m)) return;
                         w.lpstr(std::string(name));
                         w.put(static_cast<std::int32_t>(*(hdr.*m)));
                       },
                       [&](std::optional<double> Header::* m) {
                         if (!(hdr.*m)) return;
                         w.lpstr(std::string(name));
                         w.put(*(hdr.*m));
                       },
                       [&](std::optional<std::string> Header::* m) {
                         if (!(hdr.*m)) return;
                         w.lpstr(std::string(name));
                         w.lpstr(*(hdr.*m));
                       },
                       [&](std::optional<bool> Header::* m) {
                         if (!(hdr.*m)) return;
                         w.lpstr(std::string(name));
                         w.put(static_cast<std::int8_t>(*(hdr.*m) ? 1 : 0));
                       },
                       [&](std::optional<std::int64_t> Header::* m) {
                         if (!(hdr.*m)) return;
                         w.lpstr(std::string(name));
                         w.put(*(hdr.*m));
                       },
                   },
                   k->member);
      }

      /// The header's bytes. Throws if Header::order names an unknown keyword.
      inline std::string header_bytes(const fs::path& path, const Header& hdr) {
        std::vector<std::string_view> done;
        auto is_done = [&](std::string_view name) {
          for (auto d : done)
            if (d == name) return true;
          return false;
        };
        priwo::detail::ByteWriter w(hdr.endian);
        w.lpstr("HEADER_START");
        for (const auto& name : hdr.order) {
          if (name != table_start && !find_key(name))
            throw Error(path, "unknown SIGPROC header keyword '" + name + "' in Header::order");
          if (is_done(name)) continue;
          write_field(w, hdr, name);
          done.push_back(name);
        }
        for (const auto& k : keys)
          if (!is_done(k.name)) write_field(w, hdr, k.name);
        if (!is_done(table_start)) write_field(w, hdr, table_start);
        w.lpstr("HEADER_END");
        return w.buf;
      }
    }  // namespace detail

    /// The telescope named by a SIGPROC telescope_id. IDs 0-10, 64, 65 and 82
    /// follow SIGPROC's aliases.c; the others follow the IDs other tools use.
    inline std::string telescope_name(int id) {
      constexpr std::pair<int, const char*> names[] = {
          {0, "Fake"},     {1, "Arecibo"}, {2, "Ooty"},  {3, "Nancay"},     {4, "Parkes"},
          {5, "Jodrell"},  {6, "GBT"},     {7, "GMRT"},  {8, "Effelsberg"}, {9, "140ft"},
          {10, "SRT"},     {11, "LOFAR"},  {12, "VLA"},  {20, "CHIME"},     {21, "FAST"},
          {30, "MWA"},     {40, "NC"},     {41, "NGNC"}, {64, "MeerKAT"},   {65, "KAT-7"},
          {82, "eMerlin"},
      };
      for (const auto& [k, v] : names)
        if (k == id) return v;
      return "Unknown";
    }

    /// The backend named by a SIGPROC machine_id.
    inline std::string machine_name(int id) {
      constexpr std::pair<int, const char*> names[] = {
          {0, "FAKE"},     {1, "PSPM"},      {2, "WAPP"},      {3, "AOFTM"},      {4, "BPP"},
          {5, "OOTY"},     {6, "SCAMP"},     {7, "GMRTFB"},    {8, "PULSAR2000"}, {9, "PARSPEC"},
          {10, "BPSR"},    {11, "COBALT"},   {12, "PDEV"},     {14, "GMRTNEW"},   {20, "CHIME+PSR"},
          {30, "MWA-VCS"}, {31, "MWAX-VCS"}, {32, "MWAX-RTB"}, {40, "ADU"},       {41, "iTPM"},
          {64, "KAT"},     {65, "KAT-DC2"},  {82, "loft-e"},   {83, "ROACH"},     {88, "AT-PAF"},
      };
      for (const auto& [k, v] : names)
        if (k == id) return v;
      return "Unknown";
    }

    /// Read the header of a SIGPROC filterbank or time series file.
    inline Header readhdr(const fs::path& path) {
      priwo::detail::File f(path, "rb");
      return detail::readhdr(f);
    }

    /// Write a header on its own. The file is written atomically.
    inline void writehdr(const fs::path& path, const Header& hdr) {
      priwo::detail::write_file(path, detail::header_bytes(path, hdr));
    }

  }  // namespace sigproc
}  // namespace priwo
