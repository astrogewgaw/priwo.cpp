#pragma once

// Ordered headers of mixed types, for text formats whose fields map directly
// to name-value pairs (GMRT and SPOTLIGHT headers).

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace priwo {

  /// Named numbers, such as the coordinates of a beam.
  using Coords = std::vector<std::pair<std::string, double>>;

  /// A header value. std::monostate is a missing value ("NA").
  using Value = std::variant<std::monostate, bool, std::int64_t, double, std::string,
                             std::vector<std::string>, std::vector<bool>, std::vector<double>,
                             Coords, std::vector<Coords>>;

  /// Fields in the order they were first set.
  struct Record {
    std::vector<std::pair<std::string, Value>> fields;

    const Value* get(const std::string& key) const {
      for (const auto& [k, v] : fields) {
        if (k == key) return &v;
      }
      return nullptr;
    }

    void set(const std::string& key, Value value) {
      for (auto& [k, v] : fields) {
        if (k == key) {
          v = std::move(value);
          return;
        }
      }
      fields.emplace_back(key, std::move(value));
    }

    /// A number (an integer is converted).
    std::optional<double> f64(const std::string& key) const {
      const Value* v = get(key);
      if (!v) return std::nullopt;
      if (const auto* d = std::get_if<double>(v)) return *d;
      if (const auto* i = std::get_if<std::int64_t>(v)) return static_cast<double>(*i);
      return std::nullopt;
    }

    std::optional<std::int64_t> i64(const std::string& key) const {
      const Value* v = get(key);
      if (!v) return std::nullopt;
      if (const auto* i = std::get_if<std::int64_t>(v)) return *i;
      return std::nullopt;
    }

    std::optional<std::string> str(const std::string& key) const {
      const Value* v = get(key);
      if (!v) return std::nullopt;
      if (const auto* s = std::get_if<std::string>(v)) return *s;
      return std::nullopt;
    }
  };

}  // namespace priwo
