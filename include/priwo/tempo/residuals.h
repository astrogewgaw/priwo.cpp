#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "priwo/detail/io.h"

namespace priwo {
  namespace tempo {

    /// One TOA of a TEMPO residuals file (one record of src/fit.f).
    struct Residual {
      double bat = 0.0;        ///< Barycentric TOA (MJD)
      double postfit = 0.0;    ///< Postfit residual (phase)
      double postfit_s = 0.0;  ///< Postfit residual (s)
      double orbphase = 0.0;   ///< Orbital phase
      double barfreq = 0.0;    ///< Barycentric frequency (MHz)
      double weight = 0.0;     ///< Weight in the fit
      double error = 0.0;      ///< Uncertainty (us)
      double prefit = 0.0;     ///< Prefit residual (phase)
      double ddm = 0.0;        ///< DM correction
      /// Prefit residual in seconds: prefit * postfit_s / postfit.
      double prefit_s() const { return postfit != 0.0 ? prefit * postfit_s / postfit : 0.0; }
    };

    /// A TEMPO binary residuals file (resid2.tmp): Fortran unformatted
    /// records of nine float64 values, framed by 4- or 8-byte length markers.
    struct Residuals {
      std::vector<Residual> rows;
      Endian endian = Endian::little;  ///< Byte order, detected on reading
      std::size_t marker = 4;          ///< Bytes per record marker: 4 or 8
    };

    namespace detail {
      inline constexpr std::int64_t record_bytes = 9 * sizeof(double);

      inline std::int64_t marker_at(const std::string& bytes, std::size_t at, std::size_t marker,
                                    Endian e) {
        priwo::detail::ByteReader r(bytes, e, "residuals file");
        r.take(at);
        return marker == 4 ? r.get<std::int32_t>() : r.get<std::int64_t>();
      }
    }  // namespace detail

    /// Read a TEMPO residuals file. The byte order and marker size are
    /// detected from the first record.
    inline Residuals readresiduals(const fs::path& path) {
      const std::string bytes = priwo::detail::read_file(path);
      Residuals out;
      bool found = false;
      for (std::size_t marker : {std::size_t{4}, std::size_t{8}}) {
        if (found || bytes.size() < detail::record_bytes + 2 * marker) continue;
        for (Endian e : {Endian::little, Endian::big}) {
          if (!found && detail::marker_at(bytes, 0, marker, e) == detail::record_bytes
              && detail::marker_at(bytes, marker + detail::record_bytes, marker, e)
                     == detail::record_bytes) {
            out.endian = e;
            out.marker = marker;
            found = true;
          }
        }
      }
      if (!found) throw Error(path, "not a TEMPO residuals file");
      const std::size_t record = detail::record_bytes + 2 * out.marker;
      if (bytes.size() % record != 0) throw Error(path, "residuals file is truncated");
      priwo::detail::ByteReader r(bytes, out.endian, "residuals file");
      for (std::size_t i = 0; i < bytes.size() / record; ++i) {
        for (int side = 0; side < 2; ++side) {
          const std::int64_t m = out.marker == 4 ? r.get<std::int32_t>() : r.get<std::int64_t>();
          if (m != detail::record_bytes)
            throw Error(path, "corrupt record marker in record " + std::to_string(i));
          if (side == 1) break;
          Residual& row = out.rows.emplace_back();
          for (double* v : {&row.bat, &row.postfit, &row.postfit_s, &row.orbphase, &row.barfreq,
                            &row.weight, &row.error, &row.prefit, &row.ddm})
            *v = r.get<double>();
        }
      }
      return out;
    }

    /// Write a TEMPO residuals file. The file is written atomically.
    inline void writeresiduals(const fs::path& path, const Residuals& res) {
      if (res.marker != 4 && res.marker != 8)
        throw Error(path, "record markers must be 4 or 8 bytes");
      priwo::detail::ByteWriter w(res.endian);
      auto marker = [&] {
        if (res.marker == 4)
          w.put(static_cast<std::int32_t>(detail::record_bytes));
        else
          w.put(detail::record_bytes);
      };
      for (const auto& row : res.rows) {
        marker();
        for (double v : {row.bat, row.postfit, row.postfit_s, row.orbphase, row.barfreq, row.weight,
                         row.error, row.prefit, row.ddm})
          w.put(v);
        marker();
      }
      priwo::detail::write_file(path, w.buf);
    }

  }  // namespace tempo
}  // namespace priwo
