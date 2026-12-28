#pragma once

#include <string>
#include <vector>

#include "priwo/detail/io.h"
#include "priwo/presto/inf.h"

namespace priwo::presto {

  /// A PRESTO time series: a .dat file of little-endian float32 samples,
  /// plus the .inf file next to it.
  struct Dat {
    Inf inf;
    std::vector<float> data;
  };

  /// Read `path` (a .dat file) and the .inf file with the same stem. The
  /// number of samples must match the .inf file's nsamples.
  inline Dat readdat(const fs::path& path) {
    Dat dat;
    dat.inf = readinf(fs::path(path).replace_extension(".inf"));
    const std::string bytes = priwo::detail::read_file(path);
    if (bytes.size() % sizeof(float) != 0) {
      throw Error(path, "file size is not a multiple of 4 bytes");
    }
    priwo::detail::ByteReader r(bytes, Endian::little, ".dat data");
    dat.data = r.get_n<float>(bytes.size() / sizeof(float));
    if (dat.data.size() != dat.inf.nsamples) {
      throw Error(path, ".dat file has " + std::to_string(dat.data.size())
                            + " samples, but the .inf file says "
                            + std::to_string(dat.inf.nsamples));
    }
    return dat;
  }

  /// Write `path` (a .dat file) and the .inf file with the same stem. Both
  /// are checked, and written under temporary names, before either is replaced.
  inline void writedat(const fs::path& path, const Inf& inf, const std::vector<float>& data) {
    if (data.size() != inf.nsamples) {
      throw Error(path, std::to_string(data.size())
                            + " samples, but inf.nsamples = " + std::to_string(inf.nsamples));
    }
    const fs::path inf_path = fs::path(path).replace_extension(".inf");
    const std::string text = detail::format_inf(inf_path, inf);
    priwo::detail::ByteWriter w(Endian::little);
    for (float v : data) w.put(v);
    // Both are complete before either replaces a file.
    priwo::detail::AtomicFile data_file(path, w.buf), inf_file(inf_path, text);
    data_file.commit();
    inf_file.commit();
  }

  inline void writedat(const fs::path& path, const Dat& dat) { writedat(path, dat.inf, dat.data); }

}  // namespace priwo::presto
