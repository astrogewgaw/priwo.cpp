#pragma once

#include <filesystem>
#include <random>
#include <string>

namespace fs = std::filesystem;

/// Path to a file in tests/data.
inline fs::path datafile(const std::string& name) { return fs::path(PRIWO_TEST_DATA) / name; }

/// A temporary file that is removed when it goes out of scope.
struct TempFile {
  fs::path path;
  explicit TempFile(const std::string& suffix) {
    std::random_device rd;
    path = fs::temp_directory_path() / ("priwo_test_" + std::to_string(rd()) + suffix);
  }
  ~TempFile() {
    std::error_code ec;
    fs::remove(path, ec);
  }
  TempFile(const TempFile&) = delete;
  TempFile& operator=(const TempFile&) = delete;
};

#include <cstring>
#include <vector>

/// Bitwise equality, so that NaNs in the same places compare equal.
template <typename T>
bool same_bits(const std::vector<T>& a, const std::vector<T>& b) {
  return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(T)) == 0;
}

#include <fstream>
#include <iterator>

/// The whole contents of a file.
inline std::string read_bytes(const fs::path& path) {
  std::ifstream f(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}

/// Replace the contents of a file.
inline void write_bytes(const fs::path& path, const std::string& bytes) {
  std::ofstream f(path, std::ios::binary | std::ios::trunc);
  f.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

/// A path from a UTF-8 string, under both C++17 and C++20 (where u8path is
/// deprecated in favour of char8_t strings).
inline fs::path utf8_path(const std::string& s) {
#if defined(__cpp_char8_t)
  return fs::path(std::u8string(s.begin(), s.end()));
#else
  return fs::u8path(s);
#endif
}
