#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "priwo/detail/io.h"
#include "priwo/sigproc/data.h"
#include "priwo/sigproc/hdr.h"

namespace priwo {
  namespace sigproc {

    /// SIGPROC filterbank data. `data` is kept in file order: time-major,
    /// i.e. all channels of sample 0, then all channels of sample 1, and so
    /// on (nsamples x nifs x nchans).
    template <typename T = float> struct Filterbank {
      Header hdr;
      std::vector<T> data;

      std::size_t nchans() const { return static_cast<std::size_t>(hdr.nchans.value_or(0)); }
      std::size_t nifs() const { return static_cast<std::size_t>(hdr.nifs.value_or(1)); }
      std::size_t nsamples() const {
        const std::size_t row = nchans() * nifs();
        return row ? data.size() / row : 0;
      }

      /// Sample at time index t, channel c and IF i.
      T& at(std::size_t t, std::size_t c, std::size_t i = 0) {
        return data[(t * nifs() + i) * nchans() + c];
      }
      const T& at(std::size_t t, std::size_t c, std::size_t i = 0) const {
        return data[(t * nifs() + i) * nchans() + c];
      }
    };

    /// Read a SIGPROC filterbank file, unpacking 1/2/4-bit data and
    /// converting every sample to T. Throws if the data does not hold a whole
    /// number of time samples.
    template <typename T = float> Filterbank<T> readfil(const fs::path& path) {
      priwo::detail::File f(path, "rb");
      Filterbank<T> fil;
      fil.hdr = detail::readhdr(f);
      if (!fil.hdr.nchans || *fil.hdr.nchans < 1) f.fail("SIGPROC header has no valid nchans");
      fil.data = detail::read_samples<T>(f, fil.hdr, fil.nchans() * fil.nifs());
      return fil;
    }

    /// Write a SIGPROC filterbank file from time-major data. Samples are
    /// encoded according to hdr.nbits (and hdr.signedints for 8/16 bits) in
    /// hdr.endian byte order; a value that does not fit throws. The file is
    /// written atomically: on any error, nothing is left at `path`.
    template <typename T>
    void writefil(const fs::path& path, const Header& hdr, const std::vector<T>& data) {
      if (!hdr.nchans || *hdr.nchans < 1) throw Error(path, "SIGPROC header has no valid nchans");
      const std::size_t row
          = static_cast<std::size_t>(*hdr.nchans) * static_cast<std::size_t>(hdr.nifs.value_or(1));
      if (data.size() % row != 0) throw Error(path, "data size is not a multiple of nchans * nifs");
      detail::check_samples(path, hdr, data.size());
      std::string bytes = detail::header_bytes(path, hdr);
      bytes += detail::sample_bytes(path, hdr, data.data(), data.size());
      priwo::detail::write_file(path, bytes);
    }

    template <typename T> void writefil(const fs::path& path, const Filterbank<T>& fil) {
      writefil(path, fil.hdr, fil.data);
    }

  }  // namespace sigproc
}  // namespace priwo
