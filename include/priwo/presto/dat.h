#pragma once

#include <vector>

#include "priwo/detail/io.h"
#include "priwo/presto/inf.h"

namespace priwo {
  namespace presto {

    /// A PRESTO time series: a .dat file of float32 samples plus the .inf
    /// file next to it.
    struct Dat {
      Inf inf;
      std::vector<float> data;
    };

    /// Read `path` (a .dat file) and the .inf file with the same stem.
    inline Dat readdat(const fs::path& path) {
      Dat dat;
      dat.inf = readinf(fs::path(path).replace_extension(".inf"));
      priwo::detail::File f(path, "rb");
      const auto size = priwo::detail::file_size(path);
      if (size % sizeof(float) != 0) f.fail("file size is not a multiple of 4 bytes");
      f.read_n(dat.data, static_cast<std::size_t>(size / sizeof(float)));
      return dat;
    }

    /// Write `path` (a .dat file) and the .inf file with the same stem.
    inline void writedat(const fs::path& path, const Inf& inf, const std::vector<float>& data) {
      writeinf(fs::path(path).replace_extension(".inf"), inf);
      priwo::detail::File f(path, "wb");
      f.write_n(data.data(), data.size());
    }

    inline void writedat(const fs::path& path, const Dat& dat) {
      writedat(path, dat.inf, dat.data);
    }

  }  // namespace presto
}  // namespace priwo
