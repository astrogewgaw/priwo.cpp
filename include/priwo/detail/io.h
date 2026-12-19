#pragma once

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <system_error>
#include <type_traits>
#include <vector>

#if !defined(_WIN32)
#  include <sys/types.h>  // off_t, for fseeko/ftello
#endif

#if defined(__MINGW32__)
#  define PRIWO_PRINTF_FORMAT(f, a) __attribute__((format(__MINGW_PRINTF_FORMAT, f, a)))
#elif defined(__GNUC__) || defined(__clang__)
#  define PRIWO_PRINTF_FORMAT(f, a) __attribute__((format(printf, f, a)))
#else
#  define PRIWO_PRINTF_FORMAT(f, a)
#endif

namespace priwo {

  namespace fs = std::filesystem;

  namespace detail {
    /// A path as UTF-8, whichever the platform's native encoding (on Windows,
    /// path::string() throws for characters outside the current code page).
    inline std::string path_string(const fs::path& path) {
#if defined(__cpp_char8_t)
      const auto s = path.u8string();
      return std::string(s.begin(), s.end());
#else
      return path.u8string();
#endif
    }
  }  // namespace detail

  /// Exception thrown by every priwo reader and writer.
  class Error : public std::runtime_error {
   public:
    using std::runtime_error::runtime_error;
    Error(const fs::path& path, const std::string& what)
        : std::runtime_error(detail::path_string(path) + ": " + what) {}
  };

  namespace detail {

    /// Open a file in binary mode ("rb" or "wb"). Text mode is never used, so
    /// that files are written byte for byte the same on every platform.
    inline FILE* open_file(const fs::path& path, const char* mode) {
#if defined(_WIN32)
      // Native Windows paths are UTF-16: open them with the wide API, so that
      // paths outside the current code page work.
      const wchar_t* wmode = mode[0] == 'r' ? L"rb" : L"wb";
#  if defined(_MSC_VER)
      FILE* f = nullptr;
      const errno_t rc = _wfopen_s(&f, path.c_str(), wmode);
      if (rc != 0) errno = rc;
      return f;
#  else
      return _wfopen(path.c_str(), wmode);
#  endif
#else
      return std::fopen(path.c_str(), mode[0] == 'r' ? "rb" : "wb");
#endif
    }

    /// RAII wrapper around a C stdio stream that remembers its path, so that
    /// every error message can name the offending file.
    class File {
     public:
      /// Open `path` for reading ("rb") or writing ("wb").
      File(const fs::path& path, const char* mode) : path_(path) {
        errno = 0;
        f_.reset(open_file(path, mode));
        if (!f_) fail("cannot open file: " + std::generic_category().message(errno));
      }

      FILE* get() const noexcept { return f_.get(); }
      const fs::path& path() const noexcept { return path_; }

      [[noreturn]] void fail(const std::string& what) const { throw Error(path_, what); }

      /// Read exactly n bytes, throwing on a short read.
      void read_bytes(void* dst, std::size_t n) {
        if (n == 0) return;
        if (std::fread(dst, 1, n, get()) != n)
          fail(std::feof(get()) ? "unexpected end of file" : "read error");
      }

      void write_bytes(const void* src, std::size_t n) {
        if (n == 0) return;
        if (std::fwrite(src, 1, n, get()) != n) fail("write error");
      }

      template <typename T>
      T read() {
        static_assert(std::is_trivially_copyable_v<T>);
        T value;
        read_bytes(&value, sizeof(T));
        return value;
      }

      template <typename T>
      void read_n(std::vector<T>& out, std::size_t n) {
        static_assert(std::is_trivially_copyable_v<T>);
        out.resize(n);
        read_bytes(out.data(), n * sizeof(T));
      }

      template <typename T>
      void write(const T& value) {
        static_assert(std::is_trivially_copyable_v<T>);
        write_bytes(&value, sizeof(T));
      }

      template <typename T>
      void write_n(const T* data, std::size_t n) {
        static_assert(std::is_trivially_copyable_v<T>);
        write_bytes(data, n * sizeof(T));
      }

      /// Current position, in bytes (64-bit on every platform).
      std::int64_t tell() const {
#if defined(_WIN32)
        const std::int64_t pos = _ftelli64(get());
#else
        const std::int64_t pos = ftello(get());
#endif
        if (pos < 0) fail("cannot get file position");
        return pos;
      }

      void seek(std::int64_t offset, int whence = SEEK_SET) {
#if defined(_WIN32)
        const int rc = _fseeki64(get(), offset, whence);
#else
        const int rc = fseeko(get(), static_cast<off_t>(offset), whence);
#endif
        if (rc != 0) fail("seek error");
      }

      /// Read one line, without its line ending (LF or CRLF). Returns false
      /// at EOF.
      bool getline(std::string& line) {
        line.clear();
        int c;
        bool any = false;
        while ((c = std::fgetc(get())) != EOF) {
          any = true;
          if (c == '\n') break;
          line.push_back(static_cast<char>(c));
        }
        if (std::ferror(get())) fail("read error");
        if (!line.empty() && line.back() == '\r') line.pop_back();
        return any;
      }

      void printf(const char* fmt, ...) PRIWO_PRINTF_FORMAT(2, 3) {
        va_list args;
        va_start(args, fmt);
        int rc = std::vfprintf(get(), fmt, args);
        va_end(args);
        if (rc < 0) fail("write error");
      }

     private:
      fs::path path_;
      struct Closer {
        void operator()(FILE* f) const noexcept { std::fclose(f); }
      };
      std::unique_ptr<FILE, Closer> f_;
    };

    /// Size of a file in bytes.
    inline std::uintmax_t file_size(const fs::path& path) {
      std::error_code ec;
      auto n = fs::file_size(path, ec);
      if (ec) throw Error(path, "cannot get file size: " + ec.message());
      return n;
    }

    /// Reverse the byte order of a trivially copyable value.
    template <typename T>
    T byteswap(T value) {
      static_assert(std::is_trivially_copyable_v<T>);
      unsigned char bytes[sizeof(T)];
      std::memcpy(bytes, &value, sizeof(T));
      std::reverse(bytes, bytes + sizeof(T));
      std::memcpy(&value, bytes, sizeof(T));
      return value;
    }

    /// Strip leading and trailing whitespace.
    inline std::string trim(const std::string& s) {
      auto isspace = [](unsigned char c) { return std::isspace(c) != 0; };
      auto b = std::find_if_not(s.begin(), s.end(), isspace);
      auto e = std::find_if_not(s.rbegin(), s.rend(), isspace).base();
      return b < e ? std::string(b, e) : std::string();
    }

    /// Parse a whole (trimmed) string as a double, or throw.
    inline double to_double(const std::string& s, const std::string& what) {
      std::string t = trim(s);
      char* end = nullptr;
      errno = 0;
      double v = std::strtod(t.c_str(), &end);
      if (t.empty() || end == t.c_str() || errno == ERANGE)
        throw Error("cannot convert '" + s + "' to a number (" + what + ")");
      return v;
    }

    /// Parse a whole (trimmed) string as a long, or throw.
    inline long to_long(const std::string& s, const std::string& what) {
      std::string t = trim(s);
      char* end = nullptr;
      errno = 0;
      long v = std::strtol(t.c_str(), &end, 10);
      if (t.empty() || end == t.c_str() || errno == ERANGE)
        throw Error("cannot convert '" + s + "' to an integer (" + what + ")");
      return v;
    }

    /// Parse a double at `p`, skipping leading whitespace, and advance `p`
    /// past it. Returns false if there is no number there.
    inline bool scan_double(const char*& p, double& out) {
      char* end = nullptr;
      out = std::strtod(p, &end);
      if (end == p) return false;
      p = end;
      return true;
    }

    /// Parse a base-10 int at `p`, skipping leading whitespace, and advance
    /// `p` past it. Returns false if there is no number there.
    inline bool scan_int(const char*& p, int& out) {
      char* end = nullptr;
      errno = 0;
      const long v = std::strtol(p, &end, 10);
      if (end == p || errno == ERANGE || v < INT32_MIN || v > INT32_MAX) return false;
      out = static_cast<int>(v);
      p = end;
      return true;
    }

    /// Skip whitespace, then the character `c` if it is next.
    inline bool scan_char(const char*& p, char c) {
      while (std::isspace(static_cast<unsigned char>(*p))) ++p;
      if (*p != c) return false;
      ++p;
      return true;
    }

    /// snprintf into a std::string.
    template <typename... Args>
    std::string format(const char* fmt, Args... args) {
      int n = std::snprintf(nullptr, 0, fmt, args...);
      std::string out(static_cast<std::size_t>(n), '\0');
      std::snprintf(out.data(), out.size() + 1, fmt, args...);
      return out;
    }

  }  // namespace detail
}  // namespace priwo
