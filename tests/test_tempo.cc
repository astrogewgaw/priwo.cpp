#include <doctest/doctest.h>
#include <priwo/tempo/par.h>
#include <priwo/tempo/polycos.h>
#include <priwo/tempo/residuals.h>
#include <priwo/tempo/toas.h>

#include <string>
#include <vector>

#include "common.h"

using namespace priwo::tempo;

// --------------------------------------------------------------------------
// Polycos
// --------------------------------------------------------------------------

TEST_CASE("readpolycos") {
  const Polycos p = readpolycos(datafile("test.polycos"));
  REQUIRE(!p.blocks.empty());
  const Polyco& b = p.blocks[0];
  CHECK(b.psr == "1646-2142");
  CHECK(b.tmid.day == 58678);
  CHECK(b.rphase.day == 30728623742LL);
  CHECK(b.site == "27");
  CHECK(b.ncoeff() == 12);
  CHECK(b.binphase == 105.0);
  CHECK_FALSE(b.binfreq);
}

TEST_CASE("writepolycos: an edited block is formatted afresh, the rest kept") {
  Polycos p = readpolycos(datafile("test.polycos"));
  p.blocks[0].dm = 30.0;
  TempFile tmp(".polycos");
  writepolycos(tmp.path, p);
  const Polycos back = readpolycos(tmp.path);
  CHECK(back.blocks[0].dm == 30.0);
  CHECK(back.blocks[0].coeffs == p.blocks[0].coeffs);
  CHECK(back.blocks[0].rphase == p.blocks[0].rphase);
  CHECK(back.blocks[1].raw == p.blocks[1].raw);
}

TEST_CASE("readpolycos: Fortran D exponents") {
  std::string text = read_bytes(datafile("test.polycos"));
  const std::size_t start = text.find('\n', text.find('\n') + 1) + 1;
  const std::size_t e = text.find('E', start);
  text[e] = 'D';
  TempFile tmp(".polycos");
  write_bytes(tmp.path, text);
  CHECK(readpolycos(tmp.path).blocks[0].coeffs
        == readpolycos(datafile("test.polycos")).blocks[0].coeffs);
}

// --------------------------------------------------------------------------
// Par files
// --------------------------------------------------------------------------

TEST_CASE("readpar") {
  const ParFile par = readpar(datafile("test.par"));
  REQUIRE(par.get("PSR"));
  CHECK(par.str("PSRJ") == "0437-4715");
  const Param* ra = par.get("RAJ");
  REQUIRE(ra);
  CHECK(ra->value == "04:37:15.74818078");
  CHECK(ra->is_fitted());
  CHECK(ra->err == "0.00000094");
}

TEST_CASE("writepar: only edited parameters are reformatted") {
  ParFile par = readpar(datafile("test.par"));
  par.get("DM")->value = "2.65";
  par.set("NEWPARAM", "1.0");
  TempFile tmp(".par");
  writepar(tmp.path, par);
  const ParFile back = readpar(tmp.path);
  CHECK(back.str("DM") == "2.65");
  CHECK(back.str("NEWPARAM") == "1.0");
  CHECK(back.lines.size() == par.lines.size());
  CHECK(*back.get("RA")->raw == *par.get("RA")->raw);
}

TEST_CASE("parse_param: selectors") {
  const Param jump = parse_param("JUMP -fe L-wide 0.000123 1 0.00001");
  CHECK(jump.selector == std::vector<std::string>{"-fe", "L-wide"});
  CHECK(jump.value == "0.000123");
  CHECK(jump.fit == "1");
  CHECK(jump.err == "0.00001");
  const Param mjd = parse_param("JUMP MJD 50000 51000 0.1");
  CHECK(mjd.selector.size() == 3);
  CHECK(mjd.value == "0.1");
}

// --------------------------------------------------------------------------
// TOAs
// --------------------------------------------------------------------------

TEST_CASE("readtim: every format") {
  CHECK(readtim(datafile("toas_princeton.tim")).toas()[0]->format == TimFormat::princeton);
  CHECK(readtim(datafile("toas_parkes.tim")).toas()[0]->format == TimFormat::parkes);
  CHECK(readtim(datafile("toas_itoa.tim")).toas()[0]->format == TimFormat::itoa);
  const TimFile t2 = readtim(datafile("toas_tempo2.tim"));
  CHECK(t2.toas()[0]->format == TimFormat::tempo2);
  CHECK(t2.toas()[0]->site == "ao");
  CHECK(t2.lines[5].kind == TimLine::Kind::command);
}

TEST_CASE("writetim: converting TOAs to TEMPO2") {
  TimFile tim = readtim(datafile("toas_princeton.tim"));
  for (auto& l : tim.lines) {
    if (l.kind == TimLine::Kind::toa) {
      l.toa.format = TimFormat::tempo2;
      if (l.toa.name.empty()) l.toa.name = "unnamed";
    }
  }
  TimLine format;
  format.kind = TimLine::Kind::command;
  format.text = "FORMAT 1";
  tim.lines.insert(tim.lines.begin(), format);
  TempFile tmp(".tim");
  writetim(tmp.path, tim);
  const TimFile back = readtim(tmp.path);
  const auto a = tim.toas(), b = back.toas();
  REQUIRE(a.size() == b.size());
  for (std::size_t i = 0; i < a.size(); ++i) {
    CHECK(b[i]->format == TimFormat::tempo2);
    CHECK(b[i]->mjd == a[i]->mjd);
    CHECK(b[i]->freq == doctest::Approx(a[i]->freq));
  }
}

TEST_CASE("writetim: a field too wide for its column is an error") {
  TimFile tim = readtim(datafile("toas_princeton.tim"));
  for (auto& l : tim.lines) {
    if (l.kind == TimLine::Kind::toa) {
      l.toa.name = "a-name-much-too-long-for-princeton";
      break;
    }
  }
  TempFile tmp(".tim");
  CHECK_THROWS_WITH_AS(writetim(tmp.path, tim), doctest::Contains("wider"), priwo::Error);
  CHECK_FALSE(fs::exists(tmp.path));
}

// --------------------------------------------------------------------------
// Residuals
// --------------------------------------------------------------------------

TEST_CASE("readresiduals/writeresiduals") {
  const Residuals r = readresiduals(datafile("resid2.tmp"));
  CHECK(r.rows.size() == 5163);
  CHECK(r.marker == 4);
  CHECK(r.endian == priwo::Endian::little);
  Residuals big = r;
  big.endian = priwo::Endian::big;
  big.marker = 8;
  TempFile tmp(".tmp");
  writeresiduals(tmp.path, big);
  const Residuals back = readresiduals(tmp.path);
  CHECK(back.endian == priwo::Endian::big);
  CHECK(back.marker == 8);
  CHECK(back.rows.back().bat == r.rows.back().bat);
  write_bytes(tmp.path, read_bytes(datafile("resid2.tmp")).substr(0, 100));
  CHECK_THROWS_AS(readresiduals(tmp.path), priwo::Error);
}

TEST_CASE("writepolycos: a site that would run into F0 is an error") {
  Polycos p = readpolycos(datafile("test.polycos"));
  TempFile tmp(".polycos");
  for (const char* site : {"meerkat", "a b", ""}) {
    p.blocks[0].site = site;
    CHECK_THROWS_AS(writepolycos(tmp.path, p), priwo::Error);
  }
}

namespace {
  Toa made_up(TimFormat format) {
    Toa t;
    t.format = format;
    t.name = "a.ar";
    t.freq = 1400.0;
    t.mjd = {55000, 0.25};
    t.mjd_decimals = 2;
    t.error = 1.0;
    t.site = "1";
    return t;
  }
}  // namespace

TEST_CASE("format_toa: an edit keeps small values") {
  Toa t = parse_toa("a.ar 1400.12345678 55000.25 0.00012 ao", TimFormat::tempo2);
  t.site = "gbt";
  CHECK(format_toa(t) == "a.ar 1400.12345678 55000.25 0.00012 gbt");
}

TEST_CASE("format_toa: values that would not read back are errors") {
  struct Case {
    TimFormat format;
    void (*change)(Toa&);
  };
  const std::vector<Case> cases = {
      {TimFormat::itoa, [](Toa& t) { t.error = 1000.0; }},
      {TimFormat::itoa, [](Toa& t) { t.dm_offset = 1000.0; }},
      {TimFormat::parkes, [](Toa& t) { t.error = 100000.0; }},
      {TimFormat::parkes, [](Toa& t) { t.phase_offset = 100000.0; }},
      {TimFormat::princeton, [](Toa& t) { t.error = 1000000.0; }},
      {TimFormat::princeton, [](Toa& t) { t.freq = 100000.0; }},
      {TimFormat::princeton, [](Toa& t) { t.error = 0.004; }},
      {TimFormat::princeton, [](Toa& t) { t.mjd.frac = 1.25; }},
      {TimFormat::tempo2, [](Toa& t) { t.name = "a b"; }},
      {TimFormat::tempo2, [](Toa& t) { t.flags = {{"fe", ""}, {"be", "x"}}; }},
  };
  for (std::size_t i = 0; i < cases.size(); ++i) {
    CAPTURE(i);
    Toa t = made_up(cases[i].format);
    CHECK_NOTHROW(format_toa(t));
    cases[i].change(t);
    CHECK_THROWS_AS(format_toa(t), priwo::Error);
  }
}

TEST_CASE("format_toa: the MJD is rounded to the decimals that fit") {
  Toa t = made_up(TimFormat::itoa);
  t.mjd.frac = 0.12345678901239;
  t.mjd_decimals = 15;
  CHECK(format_toa(t).find("55000.1234567890124") != std::string::npos);
}

TEST_CASE("readtim: after FORMAT 1, every TOA is a TEMPO2 one") {
  TempFile tmp(".tim");
  for (std::size_t n = 0; n < 40; ++n) {
    CAPTURE(n);
    const std::string name = n == 0 ? "a" : " " + std::string(n, 'x');
    write_bytes(tmp.path, "FORMAT 1\nc a note\n" + name + " 1400.000 55000.123456789 1.0 ao\n");
    const TimFile tim = readtim(tmp.path);
    CHECK(tim.lines[1].kind == TimLine::Kind::comment);
    const Toa& t = tim.lines[2].toa;
    CHECK(t.format == TimFormat::tempo2);
    CHECK(t.freq == 1400.0);
    CHECK(t.site == "ao");
  }
}
