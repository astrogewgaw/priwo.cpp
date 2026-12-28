#include <doctest/doctest.h>
#include <priwo/priwo.h>

#include <clocale>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "common.h"

#if !defined(_WIN32)  // There, open files cannot be replaced, and links need privileges.
TEST_CASE("write_file: writers of the same file do not disturb each other") {
  const TempFile tmp(".txt");
  const std::vector<std::string> texts = {std::string(300000, 'a'), std::string(200000, 'b')};
  std::vector<int> errors(texts.size());
  std::vector<std::thread> threads;
  threads.reserve(texts.size());
  for (std::size_t i = 0; i < texts.size(); ++i) {
    threads.emplace_back([&, i] {
      for (int n = 0; n < 50; ++n) {
        try {
          priwo::detail::write_file(tmp.path, texts[i]);
          const std::string read = priwo::detail::read_file(tmp.path);
          if (read != texts[0] && read != texts[1]) ++errors[i];
        } catch (const priwo::Error&) {
          ++errors[i];
        }
      }
    });
  }
  for (auto& t : threads) t.join();
  CHECK(errors == std::vector<int>{0, 0});
}

TEST_CASE("write_file: the mode of the file is kept") {
  const TempFile tmp(".txt");
  write_bytes(tmp.path, "old");
  const auto mode = fs::perms::owner_read | fs::perms::owner_write | fs::perms::group_read;
  fs::permissions(tmp.path, mode);
  priwo::detail::write_file(tmp.path, "new");
  CHECK(fs::status(tmp.path).permissions() == mode);
}

TEST_CASE("write_file: a read-only file is not replaced") {
  const TempFile tmp(".txt");
  write_bytes(tmp.path, "keep");
  fs::permissions(tmp.path, fs::perms::owner_read);
  if (std::ofstream(tmp.path, std::ios::app)) return;  // This user may write anywhere.
  CHECK_THROWS_AS(priwo::detail::write_file(tmp.path, "new"), priwo::Error);
  CHECK(read_bytes(tmp.path) == "keep");
}

TEST_CASE("write_file: a device is written to, not replaced") {
  const TempFile link(".txt");
  fs::create_symlink("/dev/null", link.path);
  priwo::detail::write_file(link.path, "new");
  CHECK(fs::is_symlink(link.path));
  CHECK(fs::is_character_file("/dev/null"));
}

TEST_CASE("write_file: a symbolic link is followed, even a dangling one") {
  const TempFile real(".txt"), link(".txt");
  fs::create_symlink(real.path.filename(), link.path);
  for (const char* text : {"new", "changed"}) {
    priwo::detail::write_file(link.path, text);
    CHECK(fs::is_symlink(link.path));
    CHECK(read_bytes(real.path) == text);
  }
}
#endif

#if defined(__linux__)
TEST_CASE("writedat: if the .inf cannot be written, the .dat is left alone") {
  const TempFile inf(".inf");
  const fs::path path = fs::path(inf.path).replace_extension(".dat");
  write_bytes(path, "keep");
  fs::create_symlink("/dev/full", inf.path);
  const auto dat = priwo::presto::readdat(datafile("test.dat"));
  CHECK_THROWS_WITH_AS(priwo::presto::writedat(path, dat), doctest::Contains("write error"),
                       priwo::Error);
  CHECK(read_bytes(path) == "keep");
  fs::remove(path);
}
#endif

TEST_CASE("a locale with a decimal comma changes nothing") {
  const std::string old = std::setlocale(LC_ALL, nullptr);
  bool found = false;
  for (const char* name : {"de_DE.UTF-8", "de_DE", "German_Germany.1252"}) {
    found = found || std::setlocale(LC_ALL, name) != nullptr;
  }
  if (!found) {
    MESSAGE("skipped: no locale with a decimal comma");
    return;
  }
  const TempFile tmp(".txt");
  std::string inf, ahdr;
  try {
    priwo::presto::writeinf(tmp.path, priwo::presto::readinf(datafile("test.inf")));
    inf = read_bytes(tmp.path);
    priwo::gmrt::writeahdr(tmp.path, priwo::gmrt::readahdr(datafile("test_gmrt.ahdr")));
    ahdr = read_bytes(tmp.path);
  } catch (const priwo::Error& e) {
    inf = e.what();
  }
  const auto mjd = priwo::Mjd::parse("55555.5");
  const std::string number = priwo::detail::display(0.5);
  const std::string point = std::localeconv()->decimal_point;
  std::setlocale(LC_ALL, old.c_str());
  CHECK(point == ",");  // The program's own locale is left as it was.
  CHECK(inf == read_bytes(datafile("test.inf")));
  CHECK(ahdr == read_bytes(datafile("test_gmrt.ahdr")));
  CHECK(mjd->frac == 0.5);
  CHECK(number == "0.5");
}
