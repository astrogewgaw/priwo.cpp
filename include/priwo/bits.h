#pragma once

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace priwo {

  /// Order in which sub-byte samples are stored within a byte. SIGPROC
  /// filterbank data uses `little`: the first sample lives in the lowest bits.
  enum class BitOrder { little, big };

  namespace detail {
    inline void check_nbits(std::size_t nbits) {
      if (nbits != 1 && nbits != 2 && nbits != 4) {
        throw std::invalid_argument("nbits must be 1, 2 or 4");
      }
    }
  }  // namespace detail

  /// Unpack 1, 2 or 4-bit samples stored in `n` bytes at `in` into
  /// `n * 8 / nbits` bytes at `out`, one sample per byte.
  inline void unpack(const std::uint8_t* in, std::uint8_t* out, std::size_t n, std::size_t nbits,
                     BitOrder order = BitOrder::little) {
    detail::check_nbits(nbits);
    const std::size_t per = 8 / nbits;
    const unsigned mask = (1U << nbits) - 1U;
    for (std::size_t i = 0; i < n; ++i) {
      const std::uint8_t byte = in[i];
      for (std::size_t j = 0; j < per; ++j) {
        const std::size_t k = (order == BitOrder::little) ? j : per - 1 - j;
        out[i * per + k] = static_cast<std::uint8_t>((unsigned{byte} >> (j * nbits)) & mask);
      }
    }
  }

  /// Pack `n` one-per-byte samples at `in` into `n * nbits / 8` bytes at `out`.
  /// `n` must be a multiple of `8 / nbits`, and every value must fit in nbits.
  inline void pack(const std::uint8_t* in, std::uint8_t* out, std::size_t n, std::size_t nbits,
                   BitOrder order = BitOrder::little) {
    detail::check_nbits(nbits);
    const std::size_t per = 8 / nbits;
    if (n % per != 0) {
      throw std::invalid_argument("number of samples is not a multiple of 8 / nbits");
    }
    const unsigned mask = (1U << nbits) - 1U;
    for (std::size_t i = 0; i < n; ++i) {
      if (in[i] > mask) {
        throw std::invalid_argument("value " + std::to_string(in[i]) + " does not fit in "
                                    + std::to_string(nbits) + " bits");
      }
    }
    for (std::size_t i = 0; i < n / per; ++i) {
      std::uint8_t byte = 0;
      for (std::size_t j = 0; j < per; ++j) {
        const std::size_t k = (order == BitOrder::little) ? j : per - 1 - j;
        byte = static_cast<std::uint8_t>(unsigned{byte}
                                         | ((unsigned{in[i * per + k]} & mask) << (j * nbits)));
      }
      out[i] = byte;
    }
  }

  inline std::vector<std::uint8_t> unpack(const std::vector<std::uint8_t>& in, std::size_t nbits,
                                          BitOrder order = BitOrder::little) {
    detail::check_nbits(nbits);
    std::vector<std::uint8_t> out(in.size() * 8 / nbits);
    unpack(in.data(), out.data(), in.size(), nbits, order);
    return out;
  }

  inline std::vector<std::uint8_t> pack(const std::vector<std::uint8_t>& in, std::size_t nbits,
                                        BitOrder order = BitOrder::little) {
    detail::check_nbits(nbits);
    std::vector<std::uint8_t> out(in.size() * nbits / 8);
    pack(in.data(), out.data(), in.size(), nbits, order);
    return out;
  }

}  // namespace priwo
