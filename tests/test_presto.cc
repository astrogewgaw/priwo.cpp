#include <doctest/doctest.h>

#include <algorithm>
#include <complex>
#include <priwo/presto/bestprof.h>
#include <priwo/presto/dat.h>
#include <priwo/presto/fft.h>
#include <priwo/presto/inf.h>
#include <priwo/presto/pfd.h>
#include <string>
#include <utility>
#include <vector>

#include "common.h"

using namespace priwo::presto;
using OnOff = std::vector<std::pair<double, double>>;

namespace {
  void check_common(const Inf& inf) {
    CHECK(inf.bary == true);
    CHECK(inf.object == "Pulsar");
    CHECK(inf.observer == "Kenji Oba");
    CHECK(inf.mjd_i == 59000);
    CHECK(inf.mjd_f == 0.0);
    CHECK(inf.ra == Sexagesimal{0, 0, 1.0});
    CHECK(inf.dec == Sexagesimal{0, 0, -1.0});
    CHECK(inf.N == 16.0);
    CHECK(inf.dt == 6.4e-05);
    CHECK(inf.analyzer == "Space Sheriff Gavan");
  }

  void check_radio(const Inf& inf) {
    CHECK(inf.telescope == "Parkes");
    CHECK(inf.instrument == "Multibeam");
    CHECK(inf.band == "Radio");
    CHECK(inf.dm == 42.42);
    CHECK(inf.fov == 981.0);
    CHECK(inf.freq == 1182.1953125);
    CHECK(inf.num_chan == 1024);
    CHECK(inf.freqband == 400.0);
    CHECK(inf.chan_wid == 0.390625);
    CHECK(inf.notes == "Input filterbank samples have 2 bits.");
  }

  void check_same(const Inf& a, const Inf& b) {
    CHECK(a.name == b.name);
    CHECK(a.telescope == b.telescope);
    CHECK(a.instrument == b.instrument);
    CHECK(a.object == b.object);
    CHECK(a.ra == b.ra);
    CHECK(a.dec == b.dec);
    CHECK(a.observer == b.observer);
    CHECK(a.mjd_i == b.mjd_i);
    CHECK(a.mjd_f == doctest::Approx(b.mjd_f));
    CHECK(a.bary == b.bary);
    CHECK(a.N == b.N);
    CHECK(a.dt == b.dt);
    CHECK(a.onoff == b.onoff);
    CHECK(a.band == b.band);
    CHECK(a.fov == b.fov);
    CHECK(a.dm == b.dm);
    CHECK(a.freq == b.freq);
    CHECK(a.freqband == b.freqband);
    CHECK(a.num_chan == b.num_chan);
    CHECK(a.chan_wid == b.chan_wid);
    CHECK(a.energy == b.energy);
    CHECK(a.energyband == b.energyband);
    CHECK(a.filt == b.filt);
    CHECK(a.wavelen == b.wavelen);
    CHECK(a.waveband == b.waveband);
    CHECK(a.analyzer == b.analyzer);
    CHECK(a.notes == b.notes);
  }
}  // namespace

TEST_CASE("readinf: radio") {
  const Inf inf = readinf(datafile("test_radio.inf"));
  CHECK(inf.name == "fake_presto_radio");
  check_common(inf);
  check_radio(inf);
  CHECK(inf.onoff == OnOff{{0.0, 15.0}});
  CHECK_FALSE(inf.has_breaks());
}

TEST_CASE("readinf: radio with breaks") {
  const Inf inf = readinf(datafile("test_radio_breaks.inf"));
  CHECK(inf.name == "fake_presto_radio_breaks");
  check_common(inf);
  check_radio(inf);
  CHECK(inf.onoff == OnOff{{0.0, 14.0}, {15.0, 15.0}});
  CHECK(inf.has_breaks());
}

TEST_CASE("readinf: X-ray") {
  const Inf inf = readinf(datafile("test_xray.inf"));
  CHECK(inf.name == "fake_presto_xray");
  check_common(inf);
  CHECK(inf.telescope == "Chandra");
  CHECK(inf.instrument == "HRC-S");
  CHECK(inf.onoff == OnOff{{0.0, 15.0}});
  CHECK(inf.band == "X-ray");
  CHECK(inf.fov == 3.0);
  CHECK(inf.energy == 1.0);
  CHECK(inf.energyband == 5.0);
  CHECK(inf.notes == "Full ms-resolution analysis");
}

TEST_CASE("readinf: GBT radio observation (test.inf)") {
  const Inf inf = readinf(datafile("test.inf"));
  CHECK(inf.name == "GBT_J1807-0847");
  CHECK(inf.telescope == "GBT");
  CHECK(inf.instrument == "VEGAS");
  CHECK(inf.object == "J1807-0847");
  CHECK(inf.ra == Sexagesimal{18, 7, 37.9999});
  CHECK(inf.dec == Sexagesimal{-8, 47, 43.7463});
  CHECK(inf.observer == "unset");
  CHECK(inf.mjd_i == 59313);
  CHECK(inf.mjd_f == doctest::Approx(0.309837974340741));
  CHECK(inf.bary == false);
  CHECK(inf.N == 131072.0);
  CHECK(inf.dt == 0.00016384);
  CHECK(inf.onoff == OnOff{{0.0, 131071.0}});
  CHECK(inf.band == "Radio");
  CHECK(inf.fov == 234000.0);
  CHECK(inf.dm == 112.3802);
  CHECK(inf.freq == 720.78125);
  CHECK(inf.freqband == 200.0);
  CHECK(inf.num_chan == 256);
  CHECK(inf.chan_wid == 0.78125);
  CHECK(inf.analyzer == "pkumar");
  CHECK(inf.notes ==
        "Project ID unset, Date: 2021-04-09T07:26:10.001.\n"
        "4 polns were not summed.  Samples have 8 bits.");
}

TEST_CASE("writeinf: byte-exact round trip") {
  // test_xray.inf uses the legacy "(1=yes, 0=no)" labels, and test.inf ends
  // with extra blank lines; both are checked by value below.
  for (const char* name : {"test_radio.inf", "test_radio_breaks.inf"}) {
    CAPTURE(name);
    const Inf inf = readinf(datafile(name));
    TempFile tmp(".inf");
    writeinf(tmp.path, inf);
    CHECK(read_bytes(tmp.path) == read_bytes(datafile(name)));
  }
}

TEST_CASE("writeinf: round trip") {
  for (const char* name : {"test.inf", "test_radio.inf", "test_radio_breaks.inf", "test_xray.inf"}) {
    CAPTURE(name);
    const Inf inf = readinf(datafile(name));
    TempFile tmp(".inf");
    writeinf(tmp.path, inf);
    check_same(readinf(tmp.path), inf);
  }
}

TEST_CASE("writeinf: optical, artificial data, fractional MJD") {
  Inf inf;
  inf.name = "optical";
  inf.telescope = "MMT";
  inf.instrument = "camera";
  inf.object = "Crab";
  inf.ra = {5, 34, 31.94};
  inf.dec = {22, 0, 52.2};
  inf.observer = "someone";
  inf.mjd_i = 60000;
  inf.mjd_f = 0.123456789012345;
  inf.N = 1000;
  inf.dt = 1e-3;
  inf.onoff = {{0, 999}};
  inf.band = "Optical";
  inf.filt = "V";
  inf.fov = 1.5;
  inf.wavelen = 550.0;
  inf.waveband = 88.0;
  inf.analyzer = "me";
  inf.notes = "line one\nline two";
  TempFile tmp(".inf");
  writeinf(tmp.path, inf);
  check_same(readinf(tmp.path), inf);

  Inf fake;
  fake.name = "fake";
  fake.telescope = fake_telescope;
  fake.object = "fake pulsar";
  fake.N = 8;
  fake.dt = 0.5;
  fake.onoff = {{0, 7}};
  fake.analyzer = "me";
  writeinf(tmp.path, fake);
  check_same(readinf(tmp.path), fake);
}

TEST_CASE("readinf: errors") {
  CHECK_THROWS_AS(readinf(datafile("missing.inf")), priwo::Error);
  CHECK_THROWS_AS(readinf(datafile("test.bestprof")), priwo::Error);
}

TEST_CASE("readinf: CRLF line endings") {
  std::string crlf;
  for (char c : read_bytes(datafile("test.inf"))) {
    if (c == '\n') crlf += '\r';
    crlf += c;
  }
  TempFile tmp(".inf");
  write_bytes(tmp.path, crlf);
  check_same(readinf(tmp.path), readinf(datafile("test.inf")));
}

TEST_CASE("readdat/writedat") {
  const Dat dat = readdat(datafile("test.dat"));
  CHECK(dat.inf.name == "GBT_J1807-0847");
  REQUIRE(dat.data.size() == 131072);
  CHECK(dat.data.size() == static_cast<std::size_t>(dat.inf.N));
  CHECK(dat.data[0] == 444259.0f);
  CHECK(dat.data[1] == 445709.0f);
  CHECK(dat.data[2] == 445747.0f);

  TempFile tmp(".dat");
  TempFile tmpinf(".inf");  // removes the .inf written next to it
  tmpinf.path = fs::path(tmp.path).replace_extension(".inf");
  writedat(tmp.path, dat);
  CHECK(read_bytes(tmp.path) == read_bytes(datafile("test.dat")));
  const Dat back = readdat(tmp.path);
  CHECK(back.data == dat.data);
  check_same(back.inf, dat.inf);
}

TEST_CASE("readfft/writefft") {
  const FFT fft = readfft(datafile("test.fft"));
  CHECK(fft.inf.name == "GBT_J1807-0847");
  REQUIRE(fft.data.size() == 65536);
  CHECK(fft.data[0] == std::complex<float>(5.8380005e+10f, 98304.0f));
  CHECK(fft.data[1].real() == doctest::Approx(-1.3572229e+07));
  CHECK(fft.data[1].imag() == doctest::Approx(2.6292504e+07));
  CHECK(fft.data[2].real() == doctest::Approx(-2.731487e+07));
  CHECK(fft.data[2].imag() == doctest::Approx(-3.2283686e+07));

  TempFile tmp(".fft");
  TempFile tmpinf(".inf");
  tmpinf.path = fs::path(tmp.path).replace_extension(".inf");
  writefft(tmp.path, fft);
  CHECK(read_bytes(tmp.path) == read_bytes(datafile("test.fft")));
  CHECK(readfft(tmp.path).data == fft.data);
}

TEST_CASE("readbestprof") {
  const Bestprof bp = readbestprof(datafile("test.bestprof"));
  CHECK(bp.filenm == "J1646-2142_500_200_512_2.15jul2k19.raw0.fil");
  CHECK(bp.candnm == "PSR_1646-2142");
  CHECK(bp.telescope == "GMRT");
  CHECK(*bp.tepoch == doctest::Approx(58679.6856653963));
  CHECK_FALSE(bp.bepoch.has_value());
  CHECK(bp.dt == 1.024e-05);
  CHECK(bp.N == 263664000.0);
  CHECK(bp.data_avg == 11042.9913182359);
  CHECK(bp.data_std == 246.537468521724);
  CHECK(bp.proflen == 128);
  CHECK(bp.prof_avg == 22747152667.3743);
  CHECK(bp.prof_std == 353837.098935206);
  CHECK(bp.redchi == 106.001);
  CHECK(bp.chi_prob == 0.0);
  CHECK(bp.chi_sig == 112.9);
  CHECK(bp.bestdm == 29.741);
  CHECK(bp.topo.p == 5.85347537656615);
  CHECK(bp.topo.pd == 0.0);
  CHECK(bp.topo.pdd == 0.0);
  CHECK(bp.topo.p_err == 5.16e-08);
  CHECK(bp.topo.pd_err == 1.48e-13);
  CHECK(bp.topo.pdd_err == 3.55e-16);
  CHECK_FALSE(bp.bary.p.has_value());
  CHECK_FALSE(bp.bary.pdd_err.has_value());
  CHECK_FALSE(bp.orb.p.has_value());
  CHECK_FALSE(bp.orb.t.has_value());
  REQUIRE(bp.data.size() == 128);
  CHECK(bp.data[0] == 2.274448e+10);
  CHECK(bp.data[2] == 2.274407e+10);
}

TEST_CASE("writebestprof: round trip") {
  Bestprof bp = readbestprof(datafile("test.bestprof"));
  bp.bepoch = 58679.5;
  bp.bary.p = 5.8;
  bp.bary.p_err = 1e-7;
  bp.orb.p = 1000.0;
  bp.orb.x = 2.0;
  bp.orb.e = 0.1;
  bp.orb.w = 45.0;
  bp.orb.t = 58679.25;
  TempFile tmp(".bestprof");
  writebestprof(tmp.path, bp);
  const Bestprof back = readbestprof(tmp.path);
  CHECK(back.filenm == bp.filenm);
  CHECK(*back.tepoch == doctest::Approx(*bp.tepoch));
  CHECK(back.bepoch == bp.bepoch);
  CHECK(back.N == bp.N);
  CHECK(back.proflen == bp.proflen);
  CHECK(back.redchi == bp.redchi);
  CHECK(back.chi_sig == bp.chi_sig);
  CHECK(back.bestdm == bp.bestdm);
  CHECK(back.topo.p == bp.topo.p);
  CHECK(back.topo.p_err == bp.topo.p_err);
  CHECK(back.bary.p == bp.bary.p);
  CHECK(back.bary.p_err == bp.bary.p_err);
  CHECK_FALSE(back.bary.pd.has_value());
  CHECK(back.orb.p == bp.orb.p);
  CHECK(back.orb.w == bp.orb.w);
  CHECK(back.orb.t == bp.orb.t);
  CHECK(back.data == bp.data);
}

TEST_CASE("readpfd") {
  const Pfd pfd = readpfd(datafile("test.pfd"));
  CHECK(pfd.dms.size() == 257);
  CHECK(pfd.periods.size() == 201);
  CHECK(pfd.pdots.size() == 201);
  CHECK(pfd.nsub == 128);
  CHECK(pfd.npart == 60);
  CHECK(pfd.proflen == 128);
  CHECK(pfd.numchan == 512);
  CHECK(pfd.pstep == 1);
  CHECK(pfd.pdstep == 2);
  CHECK(pfd.dmstep == 1);
  CHECK(pfd.ndmfact == 1);
  CHECK(pfd.npfact == 1);
  CHECK(pfd.filenm == "J1646-2142_500_200_512_2.15jul2k19.raw0.fil");
  CHECK(pfd.candnm == "PSR_1646-2142");
  CHECK(pfd.telescope == "GMRT");
  CHECK(pfd.rastr == "16:46:18.1250");
  CHECK(pfd.decstr == "-21:42:08.9063");
  CHECK(pfd.dt == 1.024e-05);
  CHECK(pfd.startT == 0.0);
  CHECK(pfd.endT == 1.0);
  CHECK(pfd.tepoch == doctest::Approx(58679.6856653963));
  CHECK(pfd.bepoch == 0.0);
  CHECK(pfd.lofreq == 300.0);
  CHECK(pfd.chan_wid == 0.390625);
  CHECK(pfd.bestdm == 29.741);
  CHECK(pfd.topo.p1 == doctest::Approx(0.005853475376566149));
  CHECK(pfd.rawfolds.size() == 60u * 128u * 128u);
  CHECK(pfd.stats.size() == 60u * 128u * 7u);
  // The number of data points folded into each part and subband is positive.
  CHECK(pfd.stat(0, 0, 0) > 0.0);
}

TEST_CASE("writepfd: round trip") {
  const Pfd pfd = readpfd(datafile("test.pfd"));
  TempFile tmp(".pfd");
  writepfd(tmp.path, pfd);
  CHECK(fs::file_size(tmp.path) == fs::file_size(datafile("test.pfd")));
  const Pfd back = readpfd(tmp.path);
  CHECK(back.candnm == pfd.candnm);
  CHECK(back.rastr == pfd.rastr);
  CHECK(back.decstr == pfd.decstr);
  CHECK(back.tepoch == pfd.tepoch);
  CHECK(back.topo.pow == pfd.topo.pow);
  CHECK(back.topo.p1 == pfd.topo.p1);
  CHECK(back.fold.p1 == pfd.fold.p1);
  CHECK(back.orb.p == pfd.orb.p);
  CHECK(back.dms == pfd.dms);
  CHECK(back.periods == pfd.periods);
  CHECK(back.pdots == pfd.pdots);
  CHECK(same_bits(back.rawfolds, pfd.rawfolds));
  CHECK(same_bits(back.stats, pfd.stats));
}

TEST_CASE("readpfd: byte-swapped and positionless files") {
  Pfd pfd;
  pfd.nsub = 2;
  pfd.npart = 3;
  pfd.proflen = 4;
  pfd.candnm = "cand";
  pfd.dt = 1e-4;
  pfd.startT = 0.25;
  pfd.topo.pow = 3.5f;
  pfd.topo.p1 = 0.1;
  pfd.dms = {1.0, 2.0};
  pfd.rawfolds.resize(2 * 3 * 4);
  for (std::size_t i = 0; i < pfd.rawfolds.size(); ++i) pfd.rawfolds[i] = static_cast<double>(i);
  pfd.stats.assign(2 * 3 * 7, 1.0);

  // rastr/decstr are "Unknown": written in the old layout, without them.
  TempFile tmp(".pfd");
  writepfd(tmp.path, pfd);
  Pfd back = readpfd(tmp.path);
  CHECK(back.rastr == "Unknown");
  CHECK(back.dt == pfd.dt);
  CHECK(back.startT == pfd.startT);
  CHECK(back.prof(2, 1, 3) == 23.0);

  // Byte-swap every field by rewriting the file through a swapping writer:
  // simplest is to swap the 4- and 8-byte words we know the layout of.
  pfd.rastr = "01:02:03.0000";
  pfd.decstr = "-04:05:06.0000";
  writepfd(tmp.path, pfd);
  std::string bytes = read_bytes(tmp.path);
  std::size_t o = 0;
  auto swap = [&](std::size_t n) {
    std::reverse(bytes.begin() + static_cast<long>(o), bytes.begin() + static_cast<long>(o + n));
    o += n;
  };
  for (int i = 0; i < 12; ++i) swap(4);
  for (std::size_t len : {pfd.filenm.size(), pfd.candnm.size(), pfd.telescope.size(),
                          pfd.pgdev.size()}) {
    swap(4);
    o += len;
  }
  o += 32;                                   // rastr, decstr
  for (int i = 0; i < 9; ++i) swap(8);       // dt .. bestdm
  for (int i = 0; i < 3; ++i) {              // positions
    swap(4);
    swap(4);
    for (int j = 0; j < 3; ++j) swap(8);
  }
  while (o < bytes.size()) swap(8);          // orbit and arrays
  write_bytes(tmp.path, bytes);
  back = readpfd(tmp.path);
  CHECK(back.npart == 3);
  CHECK(back.rastr == pfd.rastr);
  CHECK(back.decstr == pfd.decstr);
  CHECK(back.dt == pfd.dt);
  CHECK(back.topo.pow == pfd.topo.pow);
  CHECK(back.topo.p1 == pfd.topo.p1);
  CHECK(back.dms == pfd.dms);
  CHECK(back.rawfolds == pfd.rawfolds);
}

TEST_CASE("readpfd: truncated file") {
  const Pfd pfd = readpfd(datafile("test.pfd"));
  TempFile tmp(".pfd");
  writepfd(tmp.path, pfd);
  fs::resize_file(tmp.path, fs::file_size(tmp.path) - 8);
  CHECK_THROWS_AS(readpfd(tmp.path), priwo::Error);
}
