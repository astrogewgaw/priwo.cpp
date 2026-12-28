#pragma once

#include <locale.h>  // NOLINT(modernize-deprecated-headers): newlocale

#include <algorithm>
#include <array>
#include <cctype>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <random>
#include <stdexcept>
#include <string>
#include <system_error>
#include <type_traits>
#include <utility>
#include <vector>

#if !defined(_WIN32)
#  include <sys/types.h>  // off_t, for fseeko/ftello
#endif
#if defined(__APPLE__)
#  include <xlocale.h>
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

    /// Open a file in binary mode ("rb", "wb" or "r+b"). Text mode is never used, so
    /// that files are written byte for byte the same on every platform.
    inline FILE* open_file(const fs::path& path, const char* mode) {
#if defined(_WIN32)
      // Native Windows paths are UTF-16: open them with the wide API, so that
      // paths outside the current code page work.
      const std::wstring wmode(mode, mode + std::strlen(mode));
#  if defined(_MSC_VER)
      FILE* f = nullptr;
      const errno_t rc = _wfopen_s(&f, path.c_str(), wmode.c_str());
      if (rc != 0) errno = rc;
      return f;
#  else
      return _wfopen(path.c_str(), wmode.c_str());
#  endif
#else
      return std::fopen(path.c_str(), mode);
#endif
    }

    /// RAII wrapper around a C stdio stream that remembers its path, so that
    /// every error message can name the offending file.
    class File {
    public:
      File(const fs::path& path, const char* mode) : File(path, mode, path) {}

      /// Open `path`, but call it `name` in errors.
      File(const fs::path& path, const char* mode, fs::path name) : path_(std::move(name)) {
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
        if (std::fread(dst, 1, n, get()) != n) {
          fail(std::feof(get()) ? "unexpected end of file" : "read error");
        }
      }

      void write_bytes(const void* src, std::size_t n) {
        if (n == 0) return;
        if (std::fwrite(src, 1, n, get()) != n) fail("write error");
      }

      template <typename T> T read() {
        static_assert(std::is_trivially_copyable_v<T>);
        T value;
        read_bytes(&value, sizeof(T));
        return value;
      }

      template <typename T> void write(const T& value) {
        static_assert(std::is_trivially_copyable_v<T>);
        write_bytes(&value, sizeof(T));
      }

      template <typename T> void write_n(const T* data, std::size_t n) {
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

      /// Close the file, throwing on failure: a full network disk may only be
      /// reported here.
      void close() {
        if (std::fclose(f_.release()) != 0) fail("write error");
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
    template <typename T> T byteswap(T value) {
      static_assert(std::is_trivially_copyable_v<T>);
      std::array<unsigned char, sizeof(T)> bytes{};
      std::memcpy(bytes.data(), &value, sizeof(T));
      std::reverse(bytes.begin(), bytes.end());
      std::memcpy(&value, bytes.data(), sizeof(T));
      return value;
    }

    /// Strip leading and trailing whitespace.
    inline std::string trim(const std::string& s) {
      auto isspace = [](unsigned char c) { return std::isspace(c) != 0; };
      auto b = std::find_if_not(s.begin(), s.end(), isspace);
      auto e = std::find_if_not(s.rbegin(), s.rend(), isspace).base();
      return b < e ? std::string(b, e) : std::string();
    }

    /// Makes strtod and printf use '.' in this thread, whatever locale the
    /// program has set, for as long as it lives.
    class NumericCLocale {
    public:
#if defined(_WIN32)
      NumericCLocale()
          : mode_(_configthreadlocale(_ENABLE_PER_THREAD_LOCALE)),
            old_(setlocale(LC_NUMERIC, nullptr)) {
        setlocale(LC_NUMERIC, "C");
      }
      ~NumericCLocale() {
        setlocale(LC_NUMERIC, old_.c_str());
        _configthreadlocale(mode_);
      }
#else
      NumericCLocale() : old_(uselocale(c_locale())) {}
      ~NumericCLocale() { uselocale(old_); }
#endif
      NumericCLocale(const NumericCLocale&) = delete;
      NumericCLocale& operator=(const NumericCLocale&) = delete;

    private:
#if defined(_WIN32)
      int mode_;
      std::string old_;
#else
      static locale_t c_locale() {
        static const locale_t c = newlocale(LC_ALL_MASK, "C", static_cast<locale_t>(nullptr));
        return c;
      }
      locale_t old_;
#endif
    };

    /// strtod, always with '.' as the decimal point.
    inline double to_double(const std::string& s, char** end = nullptr) {
      const NumericCLocale locale;
      return std::strtod(s.c_str(), end);
    }

    /// snprintf into a std::string, always with '.' as the decimal point.
    template <typename... Args> std::string format(const char* fmt, Args... args) {
      const NumericCLocale locale;
      int n = std::snprintf(nullptr, 0, fmt, args...);
      std::string out(static_cast<std::size_t>(n), '\0');
      std::snprintf(out.data(), out.size() + 1, fmt, args...);
      return out;
    }

    /// The whole contents of a file.
    inline std::string read_file(const fs::path& path) {
      File f(path, "rb");
      std::string out;
      std::array<char, 65536> buffer{};
      std::size_t n = 0;
      while ((n = std::fread(buffer.data(), 1, buffer.size(), f.get())) > 0) {
        out.append(buffer.data(), n);
      }
      if (std::ferror(f.get())) f.fail("read error");
      return out;
    }

    /// The file that `path` names, following symbolic links, even dangling ones.
    inline fs::path link_target(const fs::path& path) {
      constexpr int max_links = 40;  // As in Linux; ends a loop of links.
      fs::path target = path;
      std::error_code ec;
      for (int i = 0; i < max_links && fs::is_symlink(target, ec); ++i) {
        target = target.parent_path() / fs::read_symlink(target, ec);
      }
      return target;
    }

    /// A file written in full under a temporary name, next to `path`, and
    /// renamed over it by commit(). Without a commit(), or if anything fails,
    /// the temporary file is removed and `path` is left as it was. A device or
    /// a pipe cannot be replaced, and is written to directly.
    class AtomicFile {
    public:
      AtomicFile(const fs::path& path, const std::string& bytes) : target_(link_target(path)) {
        std::error_code ec;
        const fs::file_status status = fs::status(path, ec);
        const bool exists = fs::exists(status);
        if (exists && !fs::is_regular_file(status)) {
          File f(path, "wb");
          f.write_bytes(bytes.data(), bytes.size());
          f.close();
          return;
        }
        // A rename would replace even a file that may not be written.
        if (exists) File(path, "r+b");
        // Random, so that no other writer has it: not in another thread, process,
        // or machine that shares the disk.
        std::random_device random;
        tmp_ = target_;
        tmp_ += "." + std::to_string(random()) + "-" + std::to_string(random()) + ".priwo-tmp";
        try {
          File f(tmp_, "wb", path);
          if (exists) {
            fs::permissions(tmp_, status.permissions(), ec);
            if (ec) f.fail("cannot set file mode: " + ec.message());
          }
          f.write_bytes(bytes.data(), bytes.size());
          f.close();
        } catch (...) {
          discard();
          throw;
        }
      }
      ~AtomicFile() { discard(); }
      AtomicFile(const AtomicFile&) = delete;
      AtomicFile& operator=(const AtomicFile&) = delete;

      void commit() {
        if (tmp_.empty()) return;
        std::error_code ec;
        fs::rename(tmp_, target_, ec);
        if (ec) throw Error(target_, "cannot replace file: " + ec.message());
        tmp_.clear();
      }

    private:
      void discard() noexcept {
        std::error_code ignored;
        if (!tmp_.empty()) fs::remove(tmp_, ignored);
      }

      fs::path target_;
      fs::path tmp_;  ///< Empty if there is nothing to rename
    };

    /// Write `bytes` to `path` atomically.
    inline void write_file(const fs::path& path, const std::string& bytes) {
      AtomicFile(path, bytes).commit();
    }

  }  // namespace detail

  /// The byte order of a binary file.
  enum class Endian { little, big };

  namespace detail {

    inline Endian native_endian() {
      const std::uint16_t one = 1;
      unsigned char first;
      std::memcpy(&first, &one, 1);
      return first == 1 ? Endian::little : Endian::big;
    }

    /// Convert a value between native order and `e` (its own inverse).
    template <typename T> T to_endian(T value, Endian e) {
      return e == native_endian() ? value : byteswap(value);
    }

    /// Reads values of a given byte order from bytes in memory.
    class ByteReader {
    public:
      ByteReader(const std::string& bytes, Endian e, std::string what)
          : bytes_(bytes), e_(e), what_(std::move(what)) {}

      /// The next `n` bytes; throws if there are fewer.
      const char* take(std::size_t n) {
        if (n > bytes_.size() - pos_) throw Error("unexpected end of " + what_);
        const char* p = bytes_.data() + pos_;
        pos_ += n;
        return p;
      }

      template <typename T> T get() {
        static_assert(std::is_trivially_copyable_v<T>);
        T v;
        std::memcpy(&v, take(sizeof(T)), sizeof(T));
        return to_endian(v, e_);
      }

      template <typename T> std::vector<T> get_n(std::size_t n) {
        if (n > (bytes_.size() - pos_) / sizeof(T)) throw Error("unexpected end of " + what_);
        std::vector<T> out(n);
        for (auto& v : out) v = get<T>();
        return out;
      }

      std::size_t position() const noexcept { return pos_; }
      std::size_t remaining() const noexcept { return bytes_.size() - pos_; }
      Endian endian() const noexcept { return e_; }

    private:
      const std::string& bytes_;
      Endian e_;
      std::string what_;
      std::size_t pos_ = 0;
    };

    /// Builds bytes of a given byte order in memory.
    class ByteWriter {
    public:
      explicit ByteWriter(Endian e) : e_(e) {}

      template <typename T> void put(T value) {
        static_assert(std::is_trivially_copyable_v<T>);
        value = to_endian(value, e_);
        std::array<char, sizeof(T)> b{};
        std::memcpy(b.data(), &value, sizeof(T));
        buf.append(b.data(), b.size());
      }

      void bytes(const void* data, std::size_t n) { buf.append(static_cast<const char*>(data), n); }

      /// A string preceded by its int32 length.
      void lpstr(const std::string& s) {
        put(static_cast<std::int32_t>(s.size()));
        buf += s;
      }

      std::string buf;

    private:
      Endian e_;
    };

  }  // namespace detail
}  // namespace priwo
