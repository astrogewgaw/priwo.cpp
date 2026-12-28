#pragma once

#include <complex>
#include <string>
#include <vector>

#include "priwo/detail/io.h"
#include "priwo/presto/inf.h"

namespace priwo::presto {

  /// A PRESTO Fourier transform: a .fft file of little-endian complex64
  /// amplitudes, plus the .inf file next to it.
  struct FFT {
    Inf inf;
    std::vector<std::complex<float>> data;
  };

  /// Read `path` (a .fft file) and the .inf file with the same stem. The
  /// number of amplitudes must be nsamples / 2, from the .inf file.
  inline FFT readfft(const fs::path& path) {
    FFT fft;
    fft.inf = readinf(fs::path(path).replace_extension(".inf"));
    const std::string bytes = priwo::detail::read_file(path);
    if (bytes.size() % (2 * sizeof(float)) != 0) {
      throw Error(path, "file size is not a multiple of 8 bytes");
    }
    priwo::detail::ByteReader r(bytes, Endian::little, ".fft data");
    const auto raw = r.get_n<float>(bytes.size() / sizeof(float));
    fft.data.resize(raw.size() / 2);
    for (std::size_t i = 0; i < fft.data.size(); ++i) {
      fft.data[i] = std::complex<float>(raw[2 * i], raw[2 * i + 1]);
    }
    if (fft.data.size() != fft.inf.nsamples / 2) {
      throw Error(path, ".fft file has " + std::to_string(fft.data.size())
                            + " amplitudes, but the .inf file implies "
                            + std::to_string(fft.inf.nsamples / 2));
    }
    return fft;
  }

  /// Write `path` (a .fft file) and the .inf file with the same stem. Both
  /// are checked, and written under temporary names, before either is replaced.
  inline void writefft(const fs::path& path, const Inf& inf,
                       const std::vector<std::complex<float>>& data) {
    if (data.size() != inf.nsamples / 2) {
      throw Error(path, std::to_string(data.size()) + " amplitudes, but inf.nsamples / 2 = "
                            + std::to_string(inf.nsamples / 2));
    }
    const fs::path inf_path = fs::path(path).replace_extension(".inf");
    const std::string text = detail::format_inf(inf_path, inf);
    priwo::detail::ByteWriter w(Endian::little);
    for (const auto& c : data) {
      w.put(c.real());
      w.put(c.imag());
    }
    // Both are complete before either replaces a file.
    priwo::detail::AtomicFile data_file(path, w.buf), inf_file(inf_path, text);
    data_file.commit();
    inf_file.commit();
  }

  inline void writefft(const fs::path& path, const FFT& fft) { writefft(path, fft.inf, fft.data); }

}  // namespace priwo::presto
