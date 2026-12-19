#include <doctest/doctest.h>

#include <priwo/tempo/polycos.h>

#include "common.h"

using namespace priwo::tempo;

TEST_CASE("readpolycos") {
  const auto polycos = readpolycos(datafile("test.polycos"));
  REQUIRE(polycos.size() == 72);
  const Polyco& p = polycos[0];
  CHECK(p.psr == "1646-2142");
  CHECK(p.date == "14-JUL-19");
  CHECK(p.utc == 50000.0);
  CHECK(p.tmid == doctest::Approx(58678.2083333333));
  CHECK(p.dm == 29.741);
  CHECK(p.doppler == 0.605);
  CHECK(p.log10rms == -6.064);
  CHECK(p.rphase == doctest::Approx(30728623742.970901));
  CHECK(p.f0 == doctest::Approx(170.849389109675));
  CHECK(p.site == "27");
  CHECK(p.span == 60);
  CHECK(p.obsfreq == 399.805);
  CHECK(p.binphase == 105.0);
  CHECK_FALSE(p.binfreq.has_value());
  REQUIRE(p.ncoeff() == 12);
  CHECK(p.coeffs[0] == doctest::Approx(1.0969146311545774E-06));
  CHECK(p.coeffs[1] == doctest::Approx(-6.2056431791115385E-01));
  CHECK(p.coeffs[11] == doctest::Approx(5.5993354653641204E-21));
  CHECK_FALSE(polycos[1].binphase.has_value());
}

TEST_CASE("writepolycos: round trip") {
  const auto polycos = readpolycos(datafile("test.polycos"));
  TempFile tmp(".polycos");
  writepolycos(tmp.path, polycos);
  const auto back = readpolycos(tmp.path);
  REQUIRE(back.size() == polycos.size());
  for (std::size_t i = 0; i < back.size(); ++i) {
    CAPTURE(i);
    CHECK(back[i].psr == polycos[i].psr);
    CHECK(back[i].date == polycos[i].date);
    CHECK(back[i].utc == polycos[i].utc);
    CHECK(back[i].tmid == polycos[i].tmid);
    CHECK(back[i].dm == polycos[i].dm);
    CHECK(back[i].log10rms == polycos[i].log10rms);
    CHECK(back[i].rphase == polycos[i].rphase);
    CHECK(back[i].f0 == polycos[i].f0);
    CHECK(back[i].site == polycos[i].site);
    CHECK(back[i].span == polycos[i].span);
    CHECK(back[i].binphase == polycos[i].binphase);
    CHECK(back[i].coeffs == polycos[i].coeffs);
  }
}

TEST_CASE("readpolycos: Fortran exponents") {
  TempFile tmp(".polycos");
  write_bytes(tmp.path,
              "B0000+00  1-JAN-20   120000.00   58849.50000000000    10.0  1.000 -5.000\n"
              "  0.0  100.0  ao   60    4   1400.000\n"
              "  1.0D+00 -2.5D-03  3.0d+01\n"
              "  4.0D+00\n");
  const auto polycos = readpolycos(tmp.path);
  REQUIRE(polycos.size() == 1);
  CHECK(polycos[0].site == "ao");
  CHECK(polycos[0].coeffs == std::vector<double>{1.0, -2.5e-3, 30.0, 4.0});
}

TEST_CASE("readpolycos: CRLF line endings") {
  std::string text = read_bytes(datafile("test.polycos")), crlf;
  for (char c : text) {
    if (c == '\n') crlf += '\r';
    crlf += c;
  }
  TempFile tmp(".polycos");
  write_bytes(tmp.path, crlf);
  const auto a = readpolycos(datafile("test.polycos"));
  const auto b = readpolycos(tmp.path);
  REQUIRE(b.size() == a.size());
  CHECK(b[0].psr == a[0].psr);
  CHECK(b[0].binphase == a[0].binphase);
  CHECK(b.back().coeffs == a.back().coeffs);
}
