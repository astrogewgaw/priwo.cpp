#pragma once

#include <string>
#include <vector>

#include "priwo/detail/io.h"
#include "priwo/sigproc/data.h"
#include "priwo/sigproc/hdr.h"

namespace priwo {
  namespace sigproc {

    /// A SIGPROC time series (.tim): a header and one sample per time step.
    template <typename T = float> struct TimeSeries {
      Header hdr;
      std::vector<T> data;
    };

    /// Read a SIGPROC time series, converting the samples to T.
    template <typename T = float> TimeSeries<T> readtim(const fs::path& path) {
      priwo::detail::File f(path, "rb");
      TimeSeries<T> tim;
      tim.hdr = detail::readhdr(f);
      tim.data = detail::read_samples<T>(f, tim.hdr, 1);
      return tim;
    }

    /// Write a SIGPROC time series. Samples are encoded according to
    /// hdr.nbits (and hdr.signedints for 8/16 bits) in hdr.endian byte order;
    /// a value that does not fit throws. The file is written atomically.
    template <typename T>
    void writetim(const fs::path& path, const Header& hdr, const std::vector<T>& data) {
      if (hdr.nchans && *hdr.nchans != 1)
        throw Error(path, "a time series must have nchans = 1, not " + std::to_string(*hdr.nchans));
      detail::check_samples(path, hdr, data.size());
      std::string bytes = detail::header_bytes(path, hdr);
      bytes += detail::sample_bytes(path, hdr, data.data(), data.size());
      priwo::detail::write_file(path, bytes);
    }

    template <typename T> void writetim(const fs::path& path, const TimeSeries<T>& tim) {
      writetim(path, tim.hdr, tim.data);
    }

  }  // namespace sigproc
}  // namespace priwo
