#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "priwo/detail/io.h"

namespace priwo {
  namespace sigproc {

    /// A SIGPROC header. Field names follow the SIGPROC keywords; a field is
    /// empty if its keyword was absent from the file, and only present fields
    /// are written back out.
    struct Header {
      std::optional<std::string> rawdatafile;  ///< Name of the original data file
      std::optional<std::string> source_name;  ///< Name of the source
      std::optional<int> telescope_id;         ///< Telescope ID (see telescope_name)
      std::optional<int> machine_id;           ///< Backend ID (see machine_name)
      std::optional<int> data_type;            ///< 1 = filterbank, 2 = time series
      std::optional<double> az_start;          ///< Starting azimuth (deg)
      std::optional<double> za_start;          ///< Starting zenith angle (deg)
      std::optional<double> src_raj;           ///< Source RA (J2000), hhmmss.s
      std::optional<double> src_dej;           ///< Source Dec (J2000), ddmmss.s
      std::optional<double> tstart;            ///< MJD of the first sample
      std::optional<double> tsamp;             ///< Sampling time (s)
      std::optional<double> fch1;              ///< Frequency of channel 1 (MHz)
      std::optional<double> foff;              ///< Channel bandwidth (MHz)
      std::optional<double> refdm;             ///< Reference DM (pc cm^-3)
      std::optional<double> period;            ///< Folding period (s)
      std::optional<int> nchans;               ///< Number of channels
      std::optional<int> nbits;                ///< Bits per sample
      std::optional<int> nsamples;             ///< Number of samples (rarely set)
      std::optional<int> nifs;                 ///< Number of IFs
      std::optional<int> nbeams;               ///< Number of beams
      std::optional<int> ibeam;                ///< Beam number
      std::optional<int> nbins;                ///< Number of bins in a folded profile
      std::optional<int> barycentric;          ///< 1 if barycentred
      std::optional<int> pulsarcentric;        ///< 1 if pulsar-centric
      std::optional<bool> signedints;          ///< `signed`: integer samples are signed

      /// Header length in bytes, i.e. the offset of the first data byte.
      /// Filled in by readhdr; ignored by writehdr.
      std::size_t hdrlen = 0;

      /// Keywords in the order they appeared in the file, filled in by
      /// readhdr. writehdr writes present fields in this order first and any
      /// others after them, so that reading and writing a header reproduces
      /// it byte for byte.
      std::vector<std::string> order;
    };

    namespace detail {
      using Member = std::variant<std::optional<int> Header::*, std::optional<double> Header::*,
                                  std::optional<std::string> Header::*,
                                  std::optional<bool> Header::*>;

      struct Key {
        std::string_view name;
        Member member;
      };

      // Keyword table. Fields not listed in Header::order are written in this order.
      inline const Key keys[] = {
          {"rawdatafile", &Header::rawdatafile},
          {"source_name", &Header::source_name},
          {"telescope_id", &Header::telescope_id},
          {"machine_id", &Header::machine_id},
          {"data_type", &Header::data_type},
          {"az_start", &Header::az_start},
          {"za_start", &Header::za_start},
          {"src_raj", &Header::src_raj},
          {"src_dej", &Header::src_dej},
          {"tstart", &Header::tstart},
          {"tsamp", &Header::tsamp},
          {"fch1", &Header::fch1},
          {"foff", &Header::foff},
          {"refdm", &Header::refdm},
          {"period", &Header::period},
          {"nchans", &Header::nchans},
          {"nbits", &Header::nbits},
          {"nsamples", &Header::nsamples},
          {"nifs", &Header::nifs},
          {"nbeams", &Header::nbeams},
          {"ibeam", &Header::ibeam},
          {"nbins", &Header::nbins},
          {"barycentric", &Header::barycentric},
          {"pulsarcentric", &Header::pulsarcentric},
          {"signed", &Header::signedints},
      };

      constexpr std::int32_t max_strlen = 4096;

      inline std::string read_string(priwo::detail::File& f) {
        const auto len = f.read<std::int32_t>();
        if (len < 1 || len > max_strlen)
          f.fail("invalid string length " + std::to_string(len) + " in SIGPROC header");
        std::string s(static_cast<std::size_t>(len), '\0');
        f.read_bytes(s.data(), s.size());
        return s;
      }

      inline void write_string(priwo::detail::File& f, std::string_view s) {
        f.write(static_cast<std::int32_t>(s.size()));
        f.write_bytes(s.data(), s.size());
      }

      template <class... Ts>
      struct overloaded : Ts... {
        using Ts::operator()...;
      };
      template <class... Ts>
      overloaded(Ts...) -> overloaded<Ts...>;

      /// Read a header from an open stream positioned at HEADER_START.
      inline Header readhdr(priwo::detail::File& f) {
        Header hdr;
        if (read_string(f) != "HEADER_START") f.fail("not a SIGPROC file (no HEADER_START)");
        while (true) {
          const std::string key = read_string(f);
          if (key == "HEADER_END") break;
          const Key* match = nullptr;
          for (const auto& k : keys)
            if (k.name == key) match = &k;
          if (!match) f.fail("unknown SIGPROC header keyword '" + key + "'");
          hdr.order.push_back(key);
          std::visit(overloaded{
                         [&](std::optional<int> Header::*m) { hdr.*m = f.read<std::int32_t>(); },
                         [&](std::optional<double> Header::*m) { hdr.*m = f.read<double>(); },
                         [&](std::optional<std::string> Header::*m) { hdr.*m = read_string(f); },
                         [&](std::optional<bool> Header::*m) {
                           hdr.*m = f.read<std::uint8_t>() != 0;
                         },
                     },
                     match->member);
        }
        hdr.hdrlen = static_cast<std::size_t>(f.tell());
        return hdr;
      }

      inline const Key* find_key(std::string_view name) {
        for (const auto& k : keys)
          if (k.name == name) return &k;
        return nullptr;
      }

      inline void write_field(priwo::detail::File& f, const Header& hdr, const Key& k) {
        std::visit(overloaded{
                       [&](std::optional<int> Header::*m) {
                         if (!(hdr.*m)) return;
                         write_string(f, k.name);
                         f.write(static_cast<std::int32_t>(*(hdr.*m)));
                       },
                       [&](std::optional<double> Header::*m) {
                         if (!(hdr.*m)) return;
                         write_string(f, k.name);
                         f.write(*(hdr.*m));
                       },
                       [&](std::optional<std::string> Header::*m) {
                         if (!(hdr.*m)) return;
                         write_string(f, k.name);
                         write_string(f, *(hdr.*m));
                       },
                       [&](std::optional<bool> Header::*m) {
                         if (!(hdr.*m)) return;
                         write_string(f, k.name);
                         f.write(static_cast<std::uint8_t>(*(hdr.*m) ? 1 : 0));
                       },
                   },
                   k.member);
      }

      /// Check that Header::order names only known keywords.
      inline void check_order(const fs::path& path, const Header& hdr) {
        for (const auto& name : hdr.order)
          if (!find_key(name))
            throw Error(path, "unknown SIGPROC header keyword '" + name + "' in Header::order");
      }

      inline void writehdr(priwo::detail::File& f, const Header& hdr) {
        write_string(f, "HEADER_START");
        std::vector<const Key*> done;
        auto written = [&](const Key* k) {
          for (const Key* d : done)
            if (d == k) return true;
          return false;
        };
        for (const auto& name : hdr.order) {
          const Key* k = find_key(name);
          if (!k) f.fail("unknown SIGPROC header keyword '" + name + "' in Header::order");
          if (written(k)) continue;
          write_field(f, hdr, *k);
          done.push_back(k);
        }
        for (const auto& k : keys)
          if (!written(&k)) write_field(f, hdr, k);
        write_string(f, "HEADER_END");
      }
    }  // namespace detail

    /// Name of the telescope with the given SIGPROC telescope_id.
    inline std::string telescope_name(int id) {
      constexpr std::pair<int, const char*> names[] = {
          {0, "Fake"},     {1, "Arecibo"},     {2, "Ooty"},    {3, "Nancay"},  {4, "Parkes"},
          {5, "Jodrell"},  {6, "GBT"},         {7, "GMRT"},    {8, "Effelsberg"}, {9, "ATA"},
          {10, "SRT"},     {11, "LOFAR"},      {12, "VLA"},    {20, "CHIME"},  {21, "FAST"},
          {30, "MWA"},     {64, "MeerKAT"},    {65, "KAT-7"},
      };
      for (const auto& [k, v] : names)
        if (k == id) return v;
      return "Unknown";
    }

    /// Name of the backend with the given SIGPROC machine_id.
    inline std::string machine_name(int id) {
      constexpr std::pair<int, const char*> names[] = {
          {0, "FAKE"},       {1, "PSPM"},      {2, "WAPP"},     {3, "AOFTM"},    {4, "BPP"},
          {5, "OOTY"},       {6, "SCAMP"},     {7, "SPIGOT"},   {11, "BG/P"},    {12, "PDEV"},
          {20, "CHIME+PSR"}, {30, "MWA-VCS"},  {31, "MWAX-VCS"}, {32, "MWAX-RTB"}, {64, "KAT"},
          {65, "KAT-DC2"},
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

    /// Write a header on its own (overwrites `path`).
    inline void writehdr(const fs::path& path, const Header& hdr) {
      detail::check_order(path, hdr);
      priwo::detail::File f(path, "wb");
      detail::writehdr(f, hdr);
    }

  }  // namespace sigproc
}  // namespace priwo
