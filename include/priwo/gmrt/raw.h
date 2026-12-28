#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <variant>
#include <vector>

#include "priwo/detail/io.h"
#include "priwo/gmrt/hdr.h"
#include "priwo/record.h"

namespace priwo::gmrt {

  enum class HeaderKind { hdr, ahdr };

  /// GMRT raw filterbank data and its header. On disk, data are
  /// sample-major (each sample, every channel) and little-endian. `data`
  /// keeps that order: element (channel c, sample t) is data[t * nf + c].
  struct Raw {
    Record header;
    std::variant<std::vector<std::uint8_t>, std::vector<std::uint16_t>, std::vector<float>,
                 std::vector<double>>
        data;
    std::size_t nf = 0;  ///< Channels
    std::size_t nt = 0;  ///< Samples
  };

  namespace detail {
    template <typename T>
    std::vector<T> decode_raw(const fs::path& path, const std::string& bytes, std::size_t nf) {
      if (nf > std::numeric_limits<std::size_t>::max() / sizeof(T)) {
        throw Error(path, "nf is too large");
      }
      if (bytes.size() % (nf * sizeof(T)) != 0) throw Error(path, "GMRT raw data is truncated");
      priwo::detail::ByteReader r(bytes, Endian::little, "GMRT raw data");
      return r.get_n<T>(bytes.size() / sizeof(T));
    }
  }  // namespace detail

  /// Read GMRT raw data `path` and its header `path`.hdr or `path`.ahdr. The
  /// header's dt is in microseconds from a .hdr, but in seconds from a .ahdr.
  inline Raw readraw(const fs::path& path, HeaderKind kind) {
    fs::path hp = path;
    hp += kind == HeaderKind::hdr ? ".hdr" : ".ahdr";
    Raw raw;
    raw.header = kind == HeaderKind::hdr ? readhdr(hp) : readahdr(hp);
    const auto nf = raw.header.i64("nf");
    if (!nf || *nf <= 0) throw Error(hp, "nf is missing or not positive");
    raw.nf = static_cast<std::size_t>(*nf);
    const auto nbits = raw.header.i64("nbits");
    const std::string bytes = priwo::detail::read_file(path);
    switch (nbits.value_or(0)) {
      case 8:
        raw.data = detail::decode_raw<std::uint8_t>(path, bytes, raw.nf);
        break;
      case 16:
        raw.data = detail::decode_raw<std::uint16_t>(path, bytes, raw.nf);
        break;
      case 32:
        raw.data = detail::decode_raw<float>(path, bytes, raw.nf);
        break;
      case 64:
        raw.data = detail::decode_raw<double>(path, bytes, raw.nf);
        break;
      default:
        throw Error(path, "GMRT raw data with nbits = " + std::to_string(nbits.value_or(0))
                              + " is not supported");
    }
    raw.nt = std::visit([](const auto& v) { return v.size(); }, raw.data) / raw.nf;
    return raw;
  }

  /// Not supported yet: always throws.
  inline void writeraw(const fs::path& path, const Raw&, HeaderKind) {
    throw Error(path, "writing GMRT raw data is not supported");
  }

}  // namespace priwo::gmrt
