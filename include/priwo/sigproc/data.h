#pragma once

// Shared sample reading/writing for SIGPROC time series and filterbank data.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <type_traits>
#include <vector>

#include "priwo/bits.h"
#include "priwo/detail/io.h"
#include "priwo/sigproc/hdr.h"

namespace priwo::sigproc::detail {

  inline int nbits_of(const fs::path& path, const Header& hdr) {
    if (!hdr.nbits) throw Error(path, "SIGPROC header has no nbits");
    const int nbits = *hdr.nbits;
    if (nbits != 1 && nbits != 2 && nbits != 4 && nbits != 8 && nbits != 16 && nbits != 32
        && nbits != 64) {
      throw Error(path, "unsupported nbits = " + std::to_string(nbits));
    }
    return nbits;
  }

  /// Check, before anything is written, that n samples fill whole bytes.
  inline void check_samples(const fs::path& path, const Header& hdr, std::size_t n) {
    const int nbits = nbits_of(path, hdr);
    const std::size_t per = nbits < 8 ? 8 / static_cast<std::size_t>(nbits) : 1;
    if (n % per != 0) {
      throw Error(path, "number of samples (" + std::to_string(n)
                            + ") does not fill whole bytes at nbits = " + std::to_string(nbits));
    }
  }

  /// The number of samples per time step: nchans * nifs.
  inline std::size_t row_of(const fs::path& path, const Header& hdr) {
    if (!hdr.nchans || *hdr.nchans < 1) throw Error(path, "SIGPROC header has no valid nchans");
    const int nifs = hdr.nifs.value_or(1);
    if (nifs < 1) throw Error(path, "invalid nifs = " + std::to_string(nifs));
    // Two positive ints cannot overflow 64 bits; leave room for 64-bit samples.
    const std::uint64_t row = static_cast<std::uint64_t>(nifs) * static_cast<unsigned>(*hdr.nchans);
    if (row > std::numeric_limits<std::size_t>::max() / 64) {
      throw Error(path, "nchans * nifs is too large");
    }
    return static_cast<std::size_t>(row);
  }

  /// Convert a sample to T, or throw if an integer T cannot hold it exactly.
  template <typename T, typename Raw> T from_raw(const fs::path& path, Raw v) {
    if constexpr (std::is_integral_v<T>) {
      const auto x = static_cast<double>(v);  // Exact for every sample type.
      const double limit = std::ldexp(1.0, std::numeric_limits<T>::digits);
      if (!(x >= (std::is_signed_v<T> ? -limit : 0.0) && x < limit) || x != std::floor(x)) {
        throw Error(path, "sample " + priwo::detail::format("%g", x)
                              + " does not fit in the requested type");
      }
    }
    return static_cast<T>(v);
  }

  template <typename Raw, typename T>
  void decode(const fs::path& path, const std::string& payload, Endian e, std::vector<T>& out) {
    const std::size_t n = payload.size() / sizeof(Raw);
    out.resize(n);
    for (std::size_t i = 0; i < n; ++i) {
      Raw v;
      std::memcpy(&v, payload.data() + i * sizeof(Raw), sizeof(Raw));
      out[i] = from_raw<T>(path, priwo::detail::to_endian(v, e));
    }
  }

  /// Read every sample after the header, converting to T, and throwing if an
  /// integer T cannot hold a sample. `row` is the
  /// number of samples per time step (nchans * nifs); the data must hold
  /// a whole number of time steps, or the file is reported as truncated.
  template <typename T>
  std::vector<T> read_samples(priwo::detail::File& f, const Header& hdr, std::size_t row) {
    const int nbits = nbits_of(f.path(), hdr);
    const bool is_signed = hdr.signedints.value_or(false);
    const auto size = priwo::detail::file_size(f.path());
    if (size < hdr.size) f.fail("file is shorter than its header");
    const std::size_t nbytes = static_cast<std::size_t>(size) - hdr.size;
    if ((nbytes * 8) % (row * static_cast<std::size_t>(nbits)) != 0) {
      f.fail("data is truncated: " + std::to_string(nbytes)
             + " bytes is not a whole number of samples");
    }
    f.seek(static_cast<std::int64_t>(hdr.size));
    std::string payload(nbytes, '\0');
    f.read_bytes(payload.data(), nbytes);
    std::vector<T> out;
    const Endian e = hdr.endian;
    switch (nbits) {
      case 1:
      case 2:
      case 4: {
        std::vector<std::uint8_t> packed(payload.begin(), payload.end());
        const auto unpacked = priwo::unpack(packed, static_cast<std::size_t>(nbits));
        out.resize(unpacked.size());
        std::transform(unpacked.begin(), unpacked.end(), out.begin(),
                       [](std::uint8_t v) { return static_cast<T>(v); });
        break;
      }
      case 8:
        is_signed ? decode<std::int8_t>(f.path(), payload, e, out)
                  : decode<std::uint8_t>(f.path(), payload, e, out);
        break;
      case 16:
        is_signed ? decode<std::int16_t>(f.path(), payload, e, out)
                  : decode<std::uint16_t>(f.path(), payload, e, out);
        break;
      case 32:
        decode<float>(f.path(), payload, e, out);
        break;
      default:
        decode<double>(f.path(), payload, e, out);
    }
    return out;
  }

  /// Convert a value to a sample type, or throw if it cannot be stored
  /// exactly (out of range, not an integer, or NaN for integer samples).
  template <typename Raw, typename T> Raw to_raw(const fs::path& path, T v, int nbits) {
    if constexpr (std::is_floating_point_v<Raw>) {
      return static_cast<Raw>(v);
    } else {
      // Integer samples are at most 16 bits, so a double holds every value
      // they can take exactly, and the range check is exact.
      static_assert(sizeof(Raw) <= 2);
      const auto x = static_cast<double>(v);
      const auto lo = static_cast<double>(std::numeric_limits<Raw>::min());
      auto hi = static_cast<double>(std::numeric_limits<Raw>::max());
      if (nbits < 8) hi = static_cast<double>((1U << static_cast<unsigned>(nbits)) - 1U);
      if (!(x >= lo && x <= hi) || x != std::floor(x)) {
        throw Error(path, "value " + std::to_string(static_cast<double>(v)) + " does not fit in "
                              + std::to_string(nbits) + "-bit samples");
      }
      return static_cast<Raw>(v);
    }
  }

  template <typename Raw, typename T> void encode(const fs::path& path,
                                                  priwo::detail::ByteWriter& w, const T* data,
                                                  std::size_t n, int nbits) {
    for (std::size_t i = 0; i < n; ++i) w.put(to_raw<Raw>(path, data[i], nbits));
  }

  /// The bytes of samples encoded according to hdr.nbits, hdr.signedints
  /// and hdr.endian. Throws, before anything is written, if a value does
  /// not fit.
  template <typename T>
  std::string sample_bytes(const fs::path& path, const Header& hdr, const T* data, std::size_t n) {
    const int nbits = nbits_of(path, hdr);
    const bool is_signed = hdr.signedints.value_or(false);
    priwo::detail::ByteWriter w(hdr.endian);
    switch (nbits) {
      case 1:
      case 2:
      case 4: {
        std::vector<std::uint8_t> raw(n);
        for (std::size_t i = 0; i < n; ++i) raw[i] = to_raw<std::uint8_t>(path, data[i], nbits);
        const auto packed = priwo::pack(raw, static_cast<std::size_t>(nbits));
        w.bytes(packed.data(), packed.size());
        break;
      }
      case 8:
        is_signed ? encode<std::int8_t>(path, w, data, n, nbits)
                  : encode<std::uint8_t>(path, w, data, n, nbits);
        break;
      case 16:
        is_signed ? encode<std::int16_t>(path, w, data, n, nbits)
                  : encode<std::uint16_t>(path, w, data, n, nbits);
        break;
      case 32:
        encode<float>(path, w, data, n, nbits);
        break;
      default:
        encode<double>(path, w, data, n, nbits);
    }
    return w.buf;
  }
}  // namespace priwo::sigproc::detail
