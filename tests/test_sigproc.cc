#include <doctest/doctest.h>
#include <priwo/sigproc/fil.h>
#include <priwo/sigproc/hdr.h>
#include <priwo/sigproc/tim.h>

#include <array>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "common.h"

using namespace priwo::sigproc;

namespace {
  const std::array<const char*, 7> fil_files = {
      "test.fil",      "test_1bit.fil",  "test_2bit.fil",  "test_4bit.fil",
      "test_8bit.fil", "test_16bit.fil", "test_32bit.fil",
  };
  const std::array<const char*, 4> tim_files
      = {"test.tim", "test_f32.tim", "test_i8.tim", "test_ui8.tim"};

  // A SIGPROC header string: a 4-byte length followed by the characters.
  std::string sigproc_string(const std::string& s) {
    const auto n = static_cast<std::int32_t>(s.size());
    std::string out(reinterpret_cast<const char*>(&n), sizeof(n));
    return out + s;
  }
}  // namespace

// --------------------------------------------------------------------------
// Headers
// --------------------------------------------------------------------------

TEST_CASE("readhdr/writehdr: byte-exact round trip") {
  std::vector<std::string> files(std::begin(fil_files), std::end(fil_files));
  files.insert(files.end(), std::begin(tim_files), std::end(tim_files));
  for (const auto& name : files) {
    CAPTURE(name);
    const Header h = readhdr(datafile(name));
    TempFile tmp(".hdr");
    writehdr(tmp.path, h);
    CHECK(read_bytes(tmp.path) == read_bytes(datafile(name)).substr(0, h.size));
    const Header g = readhdr(tmp.path);
    CHECK(g.size == h.size);
    CHECK(g.order == h.order);
  }
}

TEST_CASE("readhdr: test_2bit.fil") {
  const Header h = readhdr(datafile("test_2bit.fil"));
  CHECK(h.size == 351);
  CHECK(h.nchans == 832);
  CHECK(h.nbits == 2);
  CHECK(h.rawdatafile == "unknown");
  CHECK(h.source_name == "J0534+2200");
  CHECK(h.machine_id == 0);
  CHECK(h.telescope_id == 4);
  CHECK(telescope_name(*h.telescope_id) == "Parkes");
  CHECK(h.src_raj == 53431.9);
  CHECK(h.src_dej == 220052.0);
  CHECK(h.az_start == 0.0);
  CHECK(h.za_start == 0.0);
  CHECK(h.data_type == 1);
  CHECK(h.fch1 == 4030.0);
  CHECK(h.foff == -4.0);
  CHECK(h.nbeams == 0);
  CHECK(h.ibeam == 0);
  CHECK(*h.tstart == doctest::Approx(58543.330387241345));
  CHECK(h.tsamp == 0.000512);
  CHECK(h.nifs == 1);
  CHECK_FALSE(h.signedints.has_value());
  CHECK(h.order
        == std::vector<std::string>{"rawdatafile", "source_name", "machine_id", "telescope_id",
                                    "src_raj", "src_dej", "az_start", "za_start", "data_type",
                                    "fch1", "foff", "nchans", "nbeams", "ibeam", "nbits", "tstart",
                                    "tsamp", "nifs"});
}

TEST_CASE("readhdr: test.fil") {
  const Header h = readhdr(datafile("test.fil"));
  CHECK(h.rawdatafile == "./small.fil");
  CHECK(h.source_name == "src1");
  CHECK(machine_name(*h.machine_id) == "FAKE");
  CHECK(telescope_name(*h.telescope_id) == "GBT");
  CHECK(*h.src_raj == doctest::Approx(122637.6361));
  CHECK(*h.src_dej == doctest::Approx(135752.112));
  CHECK(h.fch1 == 1465.0);
  CHECK(h.foff == -1.0);
  CHECK(h.nchans == 336);
  CHECK(h.nbits == 8);
  CHECK(*h.tstart == doctest::Approx(58682.620316710374));
  CHECK(*h.tsamp == doctest::Approx(0.00126646875));
  CHECK(h.barycentric == 0);
  CHECK(h.pulsarcentric == 0);
  CHECK(h.size == 389);
}

TEST_CASE("readhdr: test.tim") {
  const Header h = readhdr(datafile("test.tim"));
  CHECK(h.source_name == "J1807-0847");
  CHECK(telescope_name(*h.telescope_id) == "GBT");
  CHECK(h.src_dej == -84743.7463);
  CHECK(h.data_type == 2);
  CHECK(h.refdm == 112.3802);
  CHECK(h.fch1 == 920.0);
  CHECK(h.nchans == 1);
  CHECK(h.nbits == 32);
  CHECK(h.tsamp == 0.00016384);
  CHECK(h.size == 318);
}

TEST_CASE("writehdr: fields without an order are written in table order") {
  Header h;
  h.nbits = 8;
  h.source_name = "Pulsär";  // non-ASCII bytes pass through unchanged
  h.signedints = true;
  TempFile tmp(".hdr");
  writehdr(tmp.path, h);
  const Header g = readhdr(tmp.path);
  CHECK(g.source_name == "Pulsär");
  CHECK(g.nbits == 8);
  CHECK(g.signedints == true);
  CHECK(g.order == std::vector<std::string>{"source_name", "nbits", "signed"});
}

TEST_CASE("writehdr: unknown keyword in order is rejected") {
  Header h;
  h.order = {"bogus"};
  TempFile tmp(".hdr");
  CHECK_THROWS_WITH_AS(writehdr(tmp.path, h), doctest::Contains("bogus"), priwo::Error);
  CHECK_FALSE(fs::exists(tmp.path));
}

TEST_CASE("readhdr: errors") {
  TempFile tmp(".fil");

  SUBCASE("missing file") { CHECK_THROWS_AS(readhdr(tmp.path), priwo::Error); }
  SUBCASE("not a header") {
    write_bytes(tmp.path, std::string(64, '\0'));
    CHECK_THROWS_AS(readhdr(tmp.path), priwo::Error);
  }
  SUBCASE("not a header (text)") { CHECK_THROWS_AS(readhdr(datafile("test.inf")), priwo::Error); }
  SUBCASE("truncated") {
    write_bytes(tmp.path, read_bytes(datafile("test.fil")).substr(0, 100));
    CHECK_THROWS_WITH_AS(readhdr(tmp.path), doctest::Contains("end of file"), priwo::Error);
  }
  SUBCASE("unknown keyword") {
    write_bytes(tmp.path, sigproc_string("HEADER_START") + sigproc_string("bogus")
                              + sigproc_string("HEADER_END"));
    CHECK_THROWS_WITH_AS(readhdr(tmp.path), doctest::Contains("bogus"), priwo::Error);
  }
}

TEST_CASE("telescope and machine names") {
  CHECK(telescope_name(7) == "GMRT");
  CHECK(telescope_name(64) == "MeerKAT");
  CHECK(telescope_name(999) == "Unknown");
  CHECK(machine_name(20) == "CHIME+PSR");
  CHECK(machine_name(-1) == "Unknown");
}

// --------------------------------------------------------------------------
// Time series
// --------------------------------------------------------------------------

TEST_CASE("readtim/writetim: byte-exact round trip") {
  for (const char* name : tim_files) {
    CAPTURE(name);
    const auto tim = readtim(datafile(name));
    TempFile tmp(".tim");
    writetim(tmp.path, tim);
    CHECK(read_bytes(tmp.path) == read_bytes(datafile(name)));
  }
}

TEST_CASE("readtim: values") {
  for (const char* name : {"test_i8.tim", "test_ui8.tim", "test_f32.tim"}) {
    CAPTURE(name);
    const auto tim = readtim(datafile(name));
    REQUIRE(tim.data.size() == 16);
    for (std::size_t i = 0; i < 16; ++i) CHECK(tim.data[i] == static_cast<float>(i));
  }
  CHECK(readtim(datafile("test_i8.tim")).hdr.signedints == true);
  CHECK(readtim<std::int8_t>(datafile("test_i8.tim")).data[15] == 15);
  CHECK(readtim<std::uint8_t>(datafile("test_ui8.tim")).data[15] == 15);

  const auto tim = readtim(datafile("test.tim"));
  REQUIRE(tim.data.size() == 131130);
  CHECK(tim.data[0] == -28.0f);
  CHECK(tim.data[1] == 110.0f);
  CHECK(tim.data[2] == -190.0f);
  CHECK(tim.data.back() == 88.0f);
}

TEST_CASE("writetim: packed samples") {
  Header h;
  h.nbits = 2;
  h.nchans = 1;
  const std::vector<std::uint8_t> data{0, 1, 2, 3, 3, 2, 1, 0};
  TempFile tmp(".tim");
  writetim(tmp.path, h, data);
  CHECK(readtim<std::uint8_t>(tmp.path).data == data);
}

TEST_CASE("writetim: rejected input leaves no file behind") {
  TempFile tmp(".tim");
  Header h;
  SUBCASE("partial byte") {
    h.nbits = 1;
    CHECK_THROWS_WITH_AS(writetim(tmp.path, h, std::vector<std::uint8_t>(5)),
                         doctest::Contains("whole bytes"), priwo::Error);
  }
  SUBCASE("more than one channel") {
    h.nbits = 8;
    h.nchans = 2;
    CHECK_THROWS_WITH_AS(writetim(tmp.path, h, std::vector<std::uint8_t>(5)),
                         doctest::Contains("nchans"), priwo::Error);
  }
  SUBCASE("no nbits") {
    CHECK_THROWS_AS(writetim(tmp.path, h, std::vector<float>(5)), priwo::Error);
  }
  CHECK_FALSE(fs::exists(tmp.path));
}

TEST_CASE("readtim: truncated") {
  TempFile tmp(".tim");
  const std::string bytes = read_bytes(datafile("test.tim"));
  write_bytes(tmp.path, bytes.substr(0, bytes.size() - 1));
  CHECK_THROWS_WITH_AS(readtim(tmp.path), doctest::Contains("truncated"), priwo::Error);
}

// --------------------------------------------------------------------------
// Filterbanks
// --------------------------------------------------------------------------

TEST_CASE("readfil/writefil: byte-exact round trip") {
  for (const char* name : fil_files) {
    CAPTURE(name);
    const auto fil = readfil(datafile(name));
    CHECK(fil.data.size() == fil.nsamples() * fil.nchans());
    TempFile tmp(".fil");
    writefil(tmp.path, fil);
    CHECK(read_bytes(tmp.path) == read_bytes(datafile(name)));
  }
}

namespace {
  // data[channel 64, samples 100..109], computed independently with numpy.
  struct FilCase {
    const char* name;
    int nbits;
    std::array<float, 10> expected;
  };
  const std::array<FilCase, 6> fil_cases = {{
      {"test_1bit.fil", 1, {0, 0, 0, 0, 0, 0, 1, 1, 1, 0}},
      {"test_2bit.fil", 2, {0, 1, 0, 1, 1, 1, 2, 3, 3, 0}},
      {"test_4bit.fil", 4, {5, 7, 5, 6, 7, 7, 8, 9, 9, 6}},
      {"test_8bit.fil", 8, {85, 116, 93, 106, 120, 111, 135, 149, 152, 105}},
      {"test_16bit.fil", 16, {85, 116, 93, 106, 120, 111, 135, 149, 152, 105}},
      {"test_32bit.fil", 32, {85, 116, 93, 106, 120, 111, 135, 149, 152, 105}},
  }};
  ;
}  // namespace

TEST_CASE("readfil: values") {
  for (const auto& c : fil_cases) {
    CAPTURE(c.name);
    const auto fil = readfil(datafile(c.name));
    CHECK(fil.hdr.nbits == c.nbits);
    CHECK(fil.nchans() == 832);
    CHECK(fil.nsamples() == 4096);
    for (std::size_t i = 0; i < 10; ++i) CHECK(fil.at(100 + i, 64) == c.expected[i]);
  }
  const auto fil = readfil(datafile("test.fil"));
  CHECK(fil.nchans() == 336);
  CHECK(fil.nsamples() == 10);
}

TEST_CASE("readfil: as uint8") {
  const auto fil = readfil<std::uint8_t>(datafile("test_4bit.fil"));
  CHECK(fil.at(100, 64) == 5);
  CHECK(fil.at(107, 64) == 9);
}

TEST_CASE("writefil: multiple IFs") {
  auto fil = readfil<std::uint8_t>(datafile("test_8bit.fil"));
  const std::size_t nt = fil.nsamples(), nc = fil.nchans();
  Filterbank<std::uint8_t> two;
  two.hdr = fil.hdr;
  two.hdr.nifs = 2;
  two.data.resize(nt * 2 * nc);
  for (std::size_t t = 0; t < nt; ++t) {
    for (std::size_t c = 0; c < nc; ++c) {
      two.at(t, c, 0) = fil.at(t, c);
      two.at(t, c, 1) = static_cast<std::uint8_t>(255 - fil.at(t, c));
    }
  }
  TempFile tmp(".fil");
  writefil(tmp.path, two);
  const auto back = readfil<std::uint8_t>(tmp.path);
  CHECK(back.nifs() == 2);
  CHECK(back.nsamples() == nt);
  CHECK(back.data == two.data);
  CHECK(back.at(100, 64, 1) == 255 - 85);
}

TEST_CASE("writefil: 16 and 32 bit") {
  Header h;
  h.source_name = "fake";
  h.nchans = 4;
  h.tsamp = 1e-3;
  std::vector<float> data;
  data.reserve(std::size_t{4} * 8);
  for (int i = 0; i < 4 * 8; ++i) data.push_back(static_cast<float>(i * 1000));
  for (int nbits : {16, 32}) {
    CAPTURE(nbits);
    h.nbits = nbits;
    TempFile tmp(".fil");
    writefil(tmp.path, h, data);
    const auto back = readfil(tmp.path);
    CHECK(back.nsamples() == 8);
    CHECK(back.data == data);
  }
}

TEST_CASE("writefil: out-of-range values are rejected, not saturated") {
  Header h;
  h.nchans = 2;
  h.nbits = 8;
  TempFile tmp(".fil");
  CHECK_THROWS_WITH_AS(writefil(tmp.path, h, std::vector<float>{-5.0f, 1.0f, 2.0f, 3.0f}),
                       doctest::Contains("does not fit"), priwo::Error);
  CHECK_THROWS_AS(writefil(tmp.path, h, std::vector<float>{300.0f, 1.0f, 2.0f, 3.0f}),
                  priwo::Error);
  CHECK_THROWS_AS(writefil(tmp.path, h, std::vector<float>{1.5f, 1.0f, 2.0f, 3.0f}), priwo::Error);
  h.nbits = 2;
  CHECK_THROWS_AS(writefil(tmp.path, h, std::vector<std::uint8_t>{0, 7, 3, 1}), priwo::Error);
  CHECK_FALSE(fs::exists(tmp.path));
}

TEST_CASE("writefil: 64-bit samples and big-endian files") {
  Header h;
  h.nchans = 2;
  h.nbits = 64;
  const std::vector<double> data{0.1, -2.5, 1e300, 3.0};
  TempFile tmp(".fil");
  for (auto e : {priwo::Endian::little, priwo::Endian::big}) {
    h.endian = e;
    writefil(tmp.path, h, data);
    const auto back = readfil<double>(tmp.path);
    CHECK(back.hdr.endian == e);
    CHECK(back.data == data);
  }
}

TEST_CASE("readhdr/writehdr: frequency table") {
  Header h;
  h.nchans = 3;
  h.nbits = 8;
  h.frequency_table = std::vector<double>{1400.0, 1399.5, 1399.0};
  h.npuls = 1234567890123LL;
  TempFile tmp(".hdr");
  writehdr(tmp.path, h);
  const Header g = readhdr(tmp.path);
  CHECK(g.frequency_table == h.frequency_table);
  CHECK(g.npuls == h.npuls);
  writehdr(tmp.path, g);
  CHECK(readhdr(tmp.path).order == g.order);
}

TEST_CASE("writefil: rejected input leaves no file behind") {
  TempFile tmp(".fil");
  Header h;
  h.nchans = 4;
  h.nbits = 8;
  SUBCASE("wrong number of channels") {
    h.nchans = 3;
    CHECK_THROWS_AS(writefil(tmp.path, h, std::vector<std::uint8_t>(20)), priwo::Error);
  }
  SUBCASE("partial byte") {
    h.nchans = 3;
    h.nbits = 1;
    CHECK_THROWS_WITH_AS(writefil(tmp.path, h, std::vector<std::uint8_t>(15)),
                         doctest::Contains("whole bytes"), priwo::Error);
  }
  SUBCASE("missing nchans") {
    h.nchans.reset();
    CHECK_THROWS_WITH_AS(writefil(tmp.path, h, std::vector<std::uint8_t>(20)),
                         doctest::Contains("nchans"), priwo::Error);
  }
  SUBCASE("unsupported nbits") {
    h.nbits = 12;
    CHECK_THROWS_AS(writefil(tmp.path, h, std::vector<std::uint8_t>(20)), priwo::Error);
  }
  CHECK_FALSE(fs::exists(tmp.path));
}

TEST_CASE("readfil: truncated") {
  TempFile tmp(".fil");
  const std::string bytes = read_bytes(datafile("test_8bit.fil"));
  write_bytes(tmp.path, bytes.substr(0, bytes.size() - 1));
  CHECK_THROWS_WITH_AS(readfil(tmp.path), doctest::Contains("truncated"), priwo::Error);
}

TEST_CASE("non-ASCII file names") {
  const auto fil = readfil(datafile("test.fil"));
  const fs::path dir = fs::temp_directory_path() / utf8_path("priwo_tëst_пульсар");
  fs::create_directories(dir);
  const fs::path path = dir / utf8_path("наблюдение.fil");
  writefil(path, fil);
  CHECK(readfil(path).data == fil.data);
  try {
    readfil(dir / utf8_path("нет.fil"));
    FAIL("expected priwo::Error");
  } catch (const priwo::Error& e) {
    CHECK(std::string(e.what()).find("нет.fil") != std::string::npos);
  }
  fs::remove_all(dir);
}

TEST_CASE("readfil/writefil: bad or huge channel and IF counts are rejected") {
  TempFile tmp(".fil");
  Header h;
  h.nbits = 64;
  for (const auto& counts : {std::pair{4, 0}, {4, -1}, {1073741824, 1073741824}}) {
    CAPTURE(counts.second);
    h.nchans = counts.first;
    h.nifs = counts.second;
    writehdr(tmp.path, h);
    write_bytes(tmp.path, read_bytes(tmp.path) + std::string(64, 'a'));
    CHECK_THROWS_AS(readfil(tmp.path), priwo::Error);
    CHECK_THROWS_AS(writefil(tmp.path, h, std::vector<double>(8)), priwo::Error);
  }
}

TEST_CASE("readfil: a sample that the requested type cannot hold is an error") {
  TempFile tmp(".fil");
  Header h;
  h.nchans = 1;
  h.nbits = 32;
  for (const float bad : {256.0f, -1.0f, 1.5f, std::numeric_limits<float>::quiet_NaN()}) {
    CAPTURE(bad);
    writefil(tmp.path, h, std::vector<float>{255.0f, bad});
    CHECK_THROWS_WITH_AS(readfil<std::uint8_t>(tmp.path), doctest::Contains("does not fit"),
                         priwo::Error);
    CHECK(readfil(tmp.path).data.size() == 2);
  }
  writefil(tmp.path, h, std::vector<float>{255.0f, 0.0f});
  CHECK(readfil<std::uint8_t>(tmp.path).data == std::vector<std::uint8_t>{255, 0});
}
