#pragma once

// Shared sample reading/writing for SIGPROC time series and filterbank data.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>
#include <vector>

#include "priwo/bits.h"
#include "priwo/detail/io.h"
#include "priwo/sigproc/hdr.h"

namespace priwo {
  namespace sigproc {
    namespace detail {

      inline int nbits_of(const fs::path& path, const Header& hdr) {
        if (!hdr.nbits) throw Error(path, "SIGPROC header has no nbits");
        const int nbits = *hdr.nbits;
        if (nbits != 1 && nbits != 2 && nbits != 4 && nbits != 8 && nbits != 16 && nbits != 32)
          throw Error(path, "unsupported nbits = " + std::to_string(nbits));
        return nbits;
      }

      inline int nbits_of(const priwo::detail::File& f, const Header& hdr) {
        return nbits_of(f.path(), hdr);
      }

      /// Check, before anything is written, that n samples can be encoded.
      inline void check_samples(const fs::path& path, const Header& hdr, std::size_t n) {
        const int nbits = nbits_of(path, hdr);
        const std::size_t per = nbits < 8 ? 8 / static_cast<std::size_t>(nbits) : 1;
        if (n % per != 0)
          throw Error(path, "number of samples (" + std::to_string(n) +
                                ") does not fill whole bytes at nbits = " + std::to_string(nbits));
      }

      /// Convert every element with an explicit static_cast (the vector range
      /// constructor converts implicitly, which compilers warn about).
      template <typename T, typename Raw>
      std::vector<T> convert(const std::vector<Raw>& in) {
        std::vector<T> out(in.size());
        std::transform(in.begin(), in.end(), out.begin(),
                       [](Raw v) { return static_cast<T>(v); });
        return out;
      }

      template <typename Raw, typename T>
      std::vector<T> read_as(priwo::detail::File& f, std::size_t nbytes) {
        std::vector<Raw> raw;
        raw.resize(nbytes / sizeof(Raw));
        f.read_bytes(raw.data(), raw.size() * sizeof(Raw));
        if constexpr (std::is_same_v<Raw, T>)
          return raw;
        else
          return convert<T>(raw);
      }

      /// Read every sample after the header, converting to T. `row` is the
      /// number of samples per time step (nchans * nifs); the data must hold
      /// a whole number of time steps, or the file is reported as truncated.
      template <typename T>
      std::vector<T> read_samples(priwo::detail::File& f, const Header& hdr, std::size_t row) {
        const int nbits = nbits_of(f, hdr);
        const bool is_signed = hdr.signedints.value_or(false);
        const auto size = priwo::detail::file_size(f.path());
        if (size < hdr.hdrlen) f.fail("file is shorter than its header");
        const std::size_t nbytes = static_cast<std::size_t>(size) - hdr.hdrlen;
        if ((nbytes * 8) % (row * static_cast<std::size_t>(nbits)) != 0)
          f.fail("data is truncated: " + std::to_string(nbytes) +
                 " bytes is not a whole number of samples");
        f.seek(static_cast<std::int64_t>(hdr.hdrlen));

        switch (nbits) {
          case 1:
          case 2:
          case 4: {
            auto packed = read_as<std::uint8_t, std::uint8_t>(f, nbytes);
            auto unpacked = priwo::unpack(packed, static_cast<std::size_t>(nbits));
            if constexpr (std::is_same_v<T, std::uint8_t>)
              return unpacked;
            else
              return convert<T>(unpacked);
          }
          case 8:
            return is_signed ? read_as<std::int8_t, T>(f, nbytes)
                             : read_as<std::uint8_t, T>(f, nbytes);
          case 16:
            return is_signed ? read_as<std::int16_t, T>(f, nbytes)
                             : read_as<std::uint16_t, T>(f, nbytes);
          default:
            return read_as<float, T>(f, nbytes);
        }
      }

      /// Convert a value to an integer sample type, rounding and saturating.
      template <typename Raw, typename T>
      Raw to_raw(T v) {
        if constexpr (std::is_floating_point_v<Raw>) {
          return static_cast<Raw>(v);
        } else {
          using L = std::numeric_limits<Raw>;
          if constexpr (std::is_floating_point_v<T>) {
            if (std::isnan(v)) return 0;
            v = std::round(v);
            if (v <= static_cast<T>(L::min())) return L::min();
            if (v >= static_cast<T>(L::max())) return L::max();
            return static_cast<Raw>(v);
          } else {
            const auto x = static_cast<long long>(v);
            return static_cast<Raw>(std::clamp<long long>(x, L::min(), L::max()));
          }
        }
      }

      template <typename Raw, typename T>
      void write_as(priwo::detail::File& f, const T* data, std::size_t n) {
        if constexpr (std::is_same_v<Raw, T>) {
          f.write_n(data, n);
        } else {
          std::vector<Raw> raw(n);
          std::transform(data, data + n, raw.begin(), to_raw<Raw, T>);
          f.write_n(raw.data(), n);
        }
      }

      /// Write samples encoded according to hdr.nbits / hdr.signedints.
      template <typename T>
      void write_samples(priwo::detail::File& f, const Header& hdr, const T* data,
                         std::size_t n) {
        const int nbits = nbits_of(f, hdr);
        const bool is_signed = hdr.signedints.value_or(false);
        switch (nbits) {
          case 1:
          case 2:
          case 4: {
            const std::size_t per = 8 / static_cast<std::size_t>(nbits);
            if (n % per != 0)
              f.fail("number of samples is not a multiple of " + std::to_string(per));
            const auto maxval = static_cast<std::uint8_t>((1u << nbits) - 1u);
            std::vector<std::uint8_t> raw(n);
            std::transform(data, data + n, raw.begin(), [&](T v) {
              return std::min(to_raw<std::uint8_t, T>(v), maxval);
            });
            auto packed = priwo::pack(raw, static_cast<std::size_t>(nbits));
            f.write_n(packed.data(), packed.size());
            break;
          }
          case 8:
            is_signed ? write_as<std::int8_t>(f, data, n) : write_as<std::uint8_t>(f, data, n);
            break;
          case 16:
            is_signed ? write_as<std::int16_t>(f, data, n) : write_as<std::uint16_t>(f, data, n);
            break;
          default:
            write_as<float>(f, data, n);
        }
      }

    }  // namespace detail
  }  // namespace sigproc
}  // namespace priwo
