#pragma once

// SPOTLIGHT beam headers: "key = value" lines like the GMRT ASCII header,
// followed by beam coordinates on lines that start with a space or '#'.
// Writing SPOTLIGHT headers is not supported yet.

#include <string>
#include <utility>
#include <vector>

#include "priwo/detail/io.h"
#include "priwo/gmrt/hdr.h"
#include "priwo/record.h"

namespace priwo {
  namespace spotlight {

    /// Parse the text of a SPOTLIGHT beam header.
    inline Record parse_hdr(const std::string& text) {
      const std::string what = "SPOTLIGHT header";
      std::vector<std::string> extras;
      Record h = gmrt::detail::parse_equals(text, gmrt::detail::spotlight_fields(), what, extras);
      gmrt::detail::require(h, what);
      gmrt::detail::require_str(h, "istdate", what);
      gmrt::detail::require_str(h, "isttime", what);
      if (!h.i64("nbeams")) throw Error(what + ": missing 'nbeams'");
      gmrt::detail::add_band(h);
      // The beam coordinates follow two extra lines; the last line wins.
      std::vector<std::pair<std::string, double>> coords;
      for (std::size_t i = 2; i < extras.size(); ++i) {
        const auto fields = priwo::detail::tokens(extras[i]);
        if (fields.size() != 4) throw Error("coords: invalid beam coordinates '" + extras[i] + "'");
        coords.clear();
        const char* names[] = {"ra", "dec", "bmidx", "bmsubidx"};
        for (std::size_t j = 0; j < 4; ++j)
          coords.emplace_back(names[j], gmrt::detail::number(fields[j], names[j]));
      }
      h.set("coords", coords);
      gmrt::detail::add_datetime(h);
      return h;
    }

    inline Record readhdr(const fs::path& path) {
      try {
        return parse_hdr(priwo::detail::read_file(path));
      } catch (const Error& e) {
        throw Error(path, e.what());
      }
    }

    /// Not supported yet: always throws.
    inline void writehdr(const fs::path& path, const Record&) {
      throw Error(path, "writing SPOTLIGHT headers is not supported");
    }

  }  // namespace spotlight
}  // namespace priwo
