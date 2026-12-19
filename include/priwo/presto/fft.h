#pragma once

#include <complex>
#include <vector>

#include "priwo/detail/io.h"
#include "priwo/presto/inf.h"

namespace priwo {
  namespace presto {

    /// A PRESTO Fourier transform: a .fft file of complex64 amplitudes plus
    /// the .inf file next to it.
    struct FFT {
      Inf inf;
      std::vector<std::complex<float>> data;
    };

    /// Read `path` (a .fft file) and the .inf file with the same stem.
    inline FFT readfft(const fs::path& path) {
      FFT fft;
      fft.inf = readinf(fs::path(path).replace_extension(".inf"));
      priwo::detail::File f(path, "rb");
      const auto size = priwo::detail::file_size(path);
      if (size % sizeof(std::complex<float>) != 0) f.fail("file size is not a multiple of 8 bytes");
      f.read_n(fft.data, static_cast<std::size_t>(size / sizeof(std::complex<float>)));
      return fft;
    }

    /// Write `path` (a .fft file) and the .inf file with the same stem.
    inline void writefft(const fs::path& path, const Inf& inf,
                         const std::vector<std::complex<float>>& data) {
      writeinf(fs::path(path).replace_extension(".inf"), inf);
      priwo::detail::File f(path, "wb");
      f.write_n(data.data(), data.size());
    }

    inline void writefft(const fs::path& path, const FFT& fft) { writefft(path, fft.inf, fft.data); }

  }  // namespace presto
}  // namespace priwo
