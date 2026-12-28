#include <doctest/doctest.h>
#include <priwo/presto/bestprof.h>
#include <priwo/presto/dat.h>
#include <priwo/presto/fft.h>
#include <priwo/presto/inf.h>
#include <priwo/presto/pfd.h>

#include <complex>
#include <string>
#include <vector>

#include "common.h"

using namespace priwo::presto;

namespace {
  std::string to_crlf(const std::string& s) {
    std::string out;
    for (char c : s) {
      if (c == '\n') out += '\r';
      out += c;
    }
    return out;
  }
}  // namespace

// --------------------------------------------------------------------------
// .inf
// --------------------------------------------------------------------------

TEST_CASE("readinf: test.inf") {
  const Inf inf = readinf(datafile("test.inf"));
  CHECK(inf.name == "GBT_J1807-0847");
  CHECK(inf.ra == "18:07:37.9999");
  CHECK(inf.dec == "-08:47:43.7463");
  CHECK(inf.mjd_i == 59313);
  CHECK(inf.nsamples == 131072);
  CHECK(inf.band == "Radio");
  CHECK(inf.num_chan == 256);
  CHECK(inf.onoff.empty());
  CHECK_FALSE(inf.legacy_labels);
}

TEST_CASE("readinf: breaks and legacy labels") {
  const Inf breaks = readinf(datafile("test_radio_breaks.inf"));
  CHECK(breaks.onoff.size() == 2);
  CHECK(breaks.has_breaks());
  const Inf xray = readinf(datafile("test_xray.inf"));
  CHECK(xray.band == "X-ray");
  CHECK(xray.legacy_labels);
}

TEST_CASE("writeinf: edited values are formatted as PRESTO does") {
  Inf inf = readinf(datafile("test.inf"));
  inf.dm = 10.5;
  inf.onoff = {{0, 99}, {200, 299}};
  TempFile tmp(".inf");
  writeinf(tmp.path, inf);
  const std::string text = read_bytes(tmp.path);
  CHECK(text.find(" Dispersion measure (cm-3 pc)           =  10.5\n") != std::string::npos);
  CHECK(text.find(" Any breaks in the data? (1 yes, 0 no)  =  1\n") != std::string::npos);
  CHECK(text.find(" On/Off bin pair #  2                   =  200        , 299        \n")
        != std::string::npos);
  const Inf back = readinf(tmp.path);
  CHECK(back.onoff == inf.onoff);
  CHECK(back.notes == inf.notes);
}

TEST_CASE("readinf/writeinf: CRLF line endings") {
  TempFile tmp(".inf");
  const std::string crlf = to_crlf(read_bytes(datafile("test.inf")));
  write_bytes(tmp.path, crlf);
  const Inf inf = readinf(tmp.path);
  CHECK(inf.crlf);
  CHECK(inf.name == "GBT_J1807-0847");
  writeinf(tmp.path, inf);
  CHECK(read_bytes(tmp.path) == crlf);
}

TEST_CASE("readinf: errors") {
  TempFile tmp(".inf");
  SUBCASE("not an .inf file") { CHECK_THROWS_AS(readinf(datafile("test.par")), priwo::Error); }
  SUBCASE("unknown label") {
    std::string text = read_bytes(datafile("test.inf"));
    text.replace(text.find("Data observed by"), 16, "Data observed at");
    write_bytes(tmp.path, text);
    CHECK_THROWS_WITH_AS(readinf(tmp.path), doctest::Contains("unknown label"), priwo::Error);
  }
}

// --------------------------------------------------------------------------
// .dat and .fft
// --------------------------------------------------------------------------

TEST_CASE("readdat/writedat") {
  const Dat dat = readdat(datafile("test.dat"));
  CHECK(dat.data.size() == dat.inf.nsamples);
  TempFile tmp(".dat");
  TempFile inf(".inf");
  const fs::path path = fs::path(inf.path).replace_extension(".dat");
  writedat(path, dat);
  CHECK(read_bytes(path) == read_bytes(datafile("test.dat")));
  CHECK(read_bytes(inf.path) == read_bytes(datafile("test.inf")));
  fs::remove(path);

  Dat bad = dat;
  bad.data.pop_back();
  CHECK_THROWS_WITH_AS(writedat(path, bad), doctest::Contains("samples"), priwo::Error);
  CHECK_FALSE(fs::exists(path));
}

TEST_CASE("readfft: length must match the .inf file") {
  const FFT fft = readfft(datafile("test.fft"));
  CHECK(fft.data.size() == fft.inf.nsamples / 2);
  FFT bad = fft;
  bad.data.resize(10);
  TempFile inf(".inf");
  const fs::path path = fs::path(inf.path).replace_extension(".fft");
  CHECK_THROWS_AS(writefft(path, bad), priwo::Error);
  CHECK_FALSE(fs::exists(path));
}

// --------------------------------------------------------------------------
// .bestprof
// --------------------------------------------------------------------------

TEST_CASE("readbestprof") {
  const Bestprof bp = readbestprof(datafile("test.bestprof"));
  CHECK(bp.get("Candidate") == "PSR_1646-2142");
  CHECK(bp.get("Telescope") == "GMRT");
  CHECK(bp.number("Best DM") == 29.741);
  const auto p = bp.with_error("P_topo (ms)");
  REQUIRE(p);
  CHECK(p->first == 5.85347537656615);
  CHECK(p->second == 5.16e-08);
  CHECK_FALSE(bp.with_error("P_bary (ms)"));
  CHECK(bp.epoch_topo()->day == 58679);
  CHECK(bp.nbins() == 128);
  CHECK(bp.data[0] == 2.274448e+10);
}

TEST_CASE("writebestprof: an edited entry is the only line that changes") {
  Bestprof bp = readbestprof(datafile("test.bestprof"));
  for (auto& e : bp.header) {
    if (e.key == "Telescope") e.value = "Parkes";
  }
  TempFile tmp(".bestprof");
  writebestprof(tmp.path, bp);
  std::string expected = read_bytes(datafile("test.bestprof"));
  const auto at = expected.find("GMRT\n");
  expected.replace(at, 4, "Parkes");
  CHECK(read_bytes(tmp.path) == expected);
}

TEST_CASE("readbestprof/writebestprof: CRLF line endings") {
  TempFile tmp(".bestprof");
  const std::string crlf = to_crlf(read_bytes(datafile("test.bestprof")));
  write_bytes(tmp.path, crlf);
  const Bestprof bp = readbestprof(tmp.path);
  CHECK(bp.crlf);
  writebestprof(tmp.path, bp);
  CHECK(read_bytes(tmp.path) == crlf);
}

// --------------------------------------------------------------------------
// .pfd
// --------------------------------------------------------------------------

TEST_CASE("readpfd") {
  const Pfd pfd = readpfd(datafile("test.pfd"));
  CHECK(pfd.nsub == 128);
  CHECK(pfd.npart == 60);
  CHECK(pfd.proflen == 128);
  CHECK(pfd.telescope == "GMRT");
  CHECK(pfd.rastr == "16:46:18.1250");
  CHECK(pfd.decstr == "-21:42:08.9063");
  CHECK(pfd.endian == priwo::Endian::little);
}

TEST_CASE("writepfd: big-endian files round-trip") {
  Pfd pfd = readpfd(datafile("test.pfd"));
  pfd.endian = priwo::Endian::big;
  TempFile tmp(".pfd");
  writepfd(tmp.path, pfd);
  const Pfd back = readpfd(tmp.path);
  CHECK(back.endian == priwo::Endian::big);
  CHECK(back.rawfolds == pfd.rawfolds);
  CHECK(back.rastr == pfd.rastr);
  Pfd little = back;
  little.endian = priwo::Endian::little;
  writepfd(tmp.path, little);
  CHECK(read_bytes(tmp.path) == read_bytes(datafile("test.pfd")));
}

TEST_CASE("readpfd/writepfd: older files without a position") {
  Pfd pfd = readpfd(datafile("test.pfd"));
  pfd.rastr = unknown_position;
  pfd.decstr = unknown_position;
  TempFile tmp(".pfd");
  writepfd(tmp.path, pfd);
  CHECK(read_bytes(tmp.path).size() == read_bytes(datafile("test.pfd")).size() - 32);
  const Pfd back = readpfd(tmp.path);
  CHECK(back.rastr == unknown_position);
  CHECK(back.dt == pfd.dt);
  CHECK(same_bits(back.stats, pfd.stats));  // The stats hold NaNs.
}

TEST_CASE("writepfd: invalid input leaves no file behind") {
  Pfd pfd = readpfd(datafile("test.pfd"));
  TempFile tmp(".pfd");
  SUBCASE("bad RA") {
    pfd.rastr = "16h46m18s";
    CHECK_THROWS_WITH_AS(writepfd(tmp.path, pfd), doctest::Contains("rastr"), priwo::Error);
  }
  SUBCASE("wrong number of profile values") {
    pfd.rawfolds.pop_back();
    CHECK_THROWS_WITH_AS(writepfd(tmp.path, pfd), doctest::Contains("rawfolds"), priwo::Error);
  }
  CHECK_FALSE(fs::exists(tmp.path));
}

TEST_CASE("readpfd: truncated or padded files") {
  TempFile tmp(".pfd");
  const std::string bytes = read_bytes(datafile("test.pfd"));
  write_bytes(tmp.path, bytes.substr(0, bytes.size() - 8));
  CHECK_THROWS_WITH_AS(readpfd(tmp.path), doctest::Contains("end of"), priwo::Error);
  write_bytes(tmp.path, bytes + std::string(8, '\0'));
  CHECK_THROWS_WITH_AS(readpfd(tmp.path), doctest::Contains("unexpected bytes"), priwo::Error);
}

TEST_CASE("writeinf: the epoch carries into the day, and a bad fraction is an error") {
  Inf inf = readinf(datafile("test.inf"));
  TempFile tmp(".inf");
  for (const double frac : {1.25, -0.25}) {
    inf.mjd_f = frac;
    CHECK_THROWS_WITH_AS(writeinf(tmp.path, inf), doctest::Contains("mjd_f"), priwo::Error);
  }
  inf.mjd_i = 55000;
  inf.mjd_f = 0.9999999999999999;
  writeinf(tmp.path, inf);
  const Inf back = readinf(tmp.path);
  CHECK(back.mjd_i == 55001);
  CHECK(back.mjd_f == 0.0);
}

TEST_CASE("writeinf: a line break in a value is an error") {
  Inf inf = readinf(datafile("test.inf"));
  TempFile tmp(".inf");
  for (const char* object : {"a\nb", "a\rb"}) {
    inf.object = object;
    CHECK_THROWS_WITH_AS(writeinf(tmp.path, inf), doctest::Contains("line break"), priwo::Error);
  }
}

TEST_CASE("readbestprof/writebestprof: the profile must be as long as the header says") {
  Bestprof bp = readbestprof(datafile("test.bestprof"));
  bp.data.pop_back();
  TempFile tmp(".bestprof");
  CHECK_THROWS_WITH_AS(writebestprof(tmp.path, bp), doctest::Contains("127 bins"), priwo::Error);
  std::string text = read_bytes(datafile("test.bestprof"));
  text.erase(text.rfind('\n', text.size() - 2) + 1);
  write_bytes(tmp.path, text);
  CHECK_THROWS_WITH_AS(readbestprof(tmp.path), doctest::Contains("127 bins"), priwo::Error);
}
