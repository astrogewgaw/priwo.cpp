#include <doctest/doctest.h>
#include <priwo/gmrt/hdr.h>
#include <priwo/gmrt/raw.h>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "common.h"

namespace gmrt = priwo::gmrt;

namespace {
  std::string text() { return read_bytes(datafile("test_gmrt.ahdr")); }

  std::string replaced(std::string s, const std::string& from, const std::string& to) {
    const auto at = s.find(from);
    REQUIRE(at != std::string::npos);
    return s.replace(at, from.size(), to);
  }

  void remove(priwo::Record& r, const std::string& key) {
    r.fields.erase(std::remove_if(r.fields.begin(), r.fields.end(),
                                  [&](const auto& field) { return field.first == key; }),
                   r.fields.end());
  }
}  // namespace

TEST_CASE("gmrt: ASCII headers round-trip byte for byte") {
  const std::vector<std::pair<std::string, std::string>> changes = {
      {"", ""},
      {"= 48828.125", "= -48828.125"},
      {"Campaign\n", "Campaign \n"},
      {"= 200.000000", "= 199.500000"},  // Not channels x channel width.
      {"Host ID  ", "Beam ID                    = 2\nHost ID  "},
      {"PFB                        = OFF ", "PFB                        = ON "},
      {"taps         = NA", "taps         = 4"},
      {"DM            = 0.000000", "DM            = NA"},
      {"= 0x708ffff\n", "= 0x0\n"},
      {"= 550000000.000000", "= 1420405751.768123"},
  };
  for (const auto& change : changes) {
    CAPTURE(change.second);
    const std::string changed = replaced(text(), change.first, change.second);
    CHECK(gmrt::format_ahdr(gmrt::parse_ahdr(changed)) == changed);
  }
}

TEST_CASE("gmrt: a negative channel width puts channel 0 at the top") {
  priwo::Record r = gmrt::parse_ahdr(text());
  r.set("df", -0.048828125);
  remove(r, "fl");
  remove(r, "fh");
  CHECK(gmrt::format_ahdr(r) == replaced(text(), "= 48828.125", "= -48828.125"));
}

TEST_CASE("gmrt: a missing required field is refused, others are left out") {
  for (const char* key : {"f0", "df", "nf", "dt", "nbits", "istdate", "isttime"}) {
    CAPTURE(key);
    priwo::Record r = gmrt::parse_ahdr(text());
    remove(r, key);
    CHECK_THROWS_AS(gmrt::format_ahdr(r), priwo::Error);
  }
  priwo::Record r = gmrt::parse_ahdr(text());
  remove(r, "beammode");
  CHECK(gmrt::format_ahdr(r) == replaced(text(), "Beam mode                  = PC\n", ""));
}

TEST_CASE("gmrt: invalid values are refused, and the file is left alone") {
  const std::vector<std::pair<std::string, priwo::Value>> bad = {
      {"gtactitle", std::string("a = b")},
      {"gtactitle", std::string("a\nb")},
      {"source", std::int64_t{1}},
      {"dt", std::numeric_limits<double>::quiet_NaN()},
      {"f0", 600.0},
      {"nf", 4096.0},
      {"beamid", std::monostate{}},
      {"walsh", std::int64_t{1}},
      {"antX", std::vector<std::string>{"C00 C01"}},
      {"maskX", std::vector<bool>(65, true)},
      {"maskX", std::vector<bool>{}},
  };
  const TempFile tmp(".ahdr");
  gmrt::writeahdr(tmp.path, gmrt::parse_ahdr(text()));
  for (const auto& field : bad) {
    CAPTURE(field.first);
    priwo::Record r = gmrt::parse_ahdr(text());
    r.set(field.first, field.second);
    CHECK_THROWS_AS(gmrt::writeahdr(tmp.path, r), priwo::Error);
  }
  CHECK(read_bytes(tmp.path) == text());
}

namespace {
  // NOLINTNEXTLINE(bugprone-throwing-static-initialization)
  const std::string hdr
      = "# A made-up header.\n"
        "Site : GMRT\n"
        "Proposal :\n"
        "Date : 27/12/2026\n"
        "Num Channels : 4\n"
        "Channel width : -0.5\n"
        "Frequency Ch.1 : 500.0\n"
        "Num bits/sample : 16\n"
        "UTC : 12:34:56\n"
        "Coordinates : 05:34:31.9, 22:00:52\n"
        "Sampling Time : 0.001\n";

  struct RawFiles {
    TempFile raw{".raw"};
    fs::path header;
    RawFiles(const std::string& suffix, const std::string& text, const std::string& data)
        : header(raw.path) {
      header += suffix;
      write_bytes(header, text);
      write_bytes(raw.path, data);
    }
    ~RawFiles() { fs::remove(header); }
    RawFiles(const RawFiles&) = delete;
    RawFiles& operator=(const RawFiles&) = delete;
  };
}  // namespace

TEST_CASE("gmrt: raw data with a .hdr") {
  std::string data;
  for (char i = 0; i < 12; ++i) data += {i, 1};
  const RawFiles files(".hdr", hdr, data);
  const gmrt::Raw raw = gmrt::readraw(files.raw.path, gmrt::HeaderKind::hdr);
  CHECK(raw.nf == 4);
  CHECK(raw.nt == 3);
  CHECK(std::get<std::vector<std::uint16_t>>(raw.data)[2 * 4 + 1] == 256 + 9);
  const priwo::Record& h = raw.header;
  CHECK(h.f64("dt") == 1000.0);
  CHECK(h.f64("fl") == 498.25);
  CHECK(h.f64("fh") == 500.0);
  CHECK(h.f64("bw") == 2.0);
  CHECK(h.str("ra") == "05h34m31.9s");
  CHECK(h.str("dec") == "22d00m52s");
  CHECK(h.str("istdatetime") == "27/12/2026 12:34:56");
  CHECK(h.str("proposal") == "");
}

TEST_CASE("gmrt: raw data with a .ahdr, whole or truncated") {
  const std::string row(4096 * std::size_t{2}, '\1');
  const RawFiles files(".ahdr", text(), row + row);
  CHECK(gmrt::readraw(files.raw.path, gmrt::HeaderKind::ahdr).nt == 2);
  write_bytes(files.raw.path, row + "0");
  CHECK_THROWS_WITH_AS(gmrt::readraw(files.raw.path, gmrt::HeaderKind::ahdr),
                       doctest::Contains("truncated"), priwo::Error);
}

TEST_CASE("gmrt: a huge channel count is rejected") {
  const std::string huge
      = replaced(replaced(hdr, ": 4\n", ": 2305843009213693952\n"), ": 16", ": 64");
  const RawFiles files(".hdr", huge, std::string(8, '\0'));
  CHECK_THROWS_WITH_AS(gmrt::readraw(files.raw.path, gmrt::HeaderKind::hdr),
                       doctest::Contains("too large"), priwo::Error);
}
