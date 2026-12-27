#include <doctest/doctest.h>
#include <priwo/spotlight/hdr.h>

#include <cstdint>
#include <string>
#include <variant>
#include <vector>

#include "common.h"

namespace spotlight = priwo::spotlight;

namespace {
  // A synthetic band 4 header: host 3 of 16, with ten beams a host, two of them dumped.
  spotlight::Header header() {
    spotlight::Header h;
    h.fname = "scan.raw.3.ahdr";
    h.beamid = h.hostid = 3;
    h.hostname = "rggpu23";
    h.gtaccode = "50_042";
    h.observer = "Observer";
    h.gtactitle = "A test";
    h.source = "CRAB";
    h.ra = 2.5;
    h.dec = 0.25;
    h.nf = 4096;
    h.bw = 200.0;
    h.f0 = 750.0;
    h.df = -0.048828125;
    h.dt = 1310.72;
    h.mask_x = 0x5;
    h.ant_x = {"C00", "C02"};
    h.mask_y = 1U << 29U;
    h.ant_y = {"W06"};
    h.beammode = "PC";
    h.dm = 12.5;
    h.nbaselines = 6;
    h.nbeams = 160;
    h.nbeamsperhost = 10;
    h.beams = {{0.25, -0.5, 30, 3}, {0.3125, -0.5, 31, 3}};
    h.istdate = "01/01/2026";
    h.isttime = "05:30:00.250000500";
    return h;
  }

  // As Dump_multi-beam_FRB_SHM writes it, trailing spaces included.
  const char* const expected
      = "Header file                = scan.raw.3.ahdr\n"
        "Beam ID                    = 3\n"
        "Host ID                    = 3\n"
        "Host name                  = rggpu23\n"
        "GTAC code                  = 50_042\n"
        "Observer                   = Observer\n"
        "GTAC title                 = A test\n"
        "Source                     = CRAB\n"
        "Source RA (Rad)            = 2.500000\n"
        "Source DEC (Rad)           = 0.250000\n"
        "Channels                   = 4096\n"
        "Bandwidth (MHz)            = 200.000000\n"
        "Frequency Ch. 0  (Hz)      = 750000000.000000\n"
        "Channel width (Hz)         = -48828.125000\n"
        "Sampling time  (uSec)      = 1310.72\n"
        "Antenna mask pol1          = 0x5\n"
        "Antennas pol1              = C00 C02 \n"
        "Antenna mask pol2          = 0x20000000\n"
        "Antennas pol2              = W06 \n"
        "Beam mode                  = PC\n"
        "No. of stokes              = 1\n"
        "Num bits/sample            = 8\n"
        "De-Disperion DM            = 12.500000\n"
        "## -------------------------------------------------------\n"
        "No. of PC Baselines        = 6\n"
        "Total No. of Beams         = 160 \n"
        "Total No. of Beams/host    = 10\n"
        "## -         RA             DEC   BM-Idx   BM-SubIdx\n"
        "   0.2500000000   -0.5000000000       30           3\n"
        "   0.3125000000   -0.5000000000       31           3\n"
        "Date                       = 01/01/2026\n"
        "IST Time                   = 05:30:00.250000500\n";
}  // namespace

TEST_CASE("spotlight: a header is written in Dump_multi-beam_FRB_SHM's format") {
  CHECK(spotlight::format_hdr(header()) == expected);
  const TempFile tmp(".ahdr");
  spotlight::writehdr(tmp.path, header());
  CHECK(read_bytes(tmp.path) == expected);
}

TEST_CASE("spotlight: a written header reads back") {
  const TempFile tmp(".ahdr");
  spotlight::writehdr(tmp.path, header());
  const priwo::Record r = spotlight::readhdr(tmp.path);
  CHECK(r.str("fname") == "scan.raw.3.ahdr");
  CHECK(r.i64("hostid") == 3);
  CHECK(r.str("source") == "CRAB");
  CHECK(r.i64("nf") == 4096);
  CHECK(r.f64("fh") == 750.0);  // The channel width is negative: channel 0 is the highest.
  CHECK(r.f64("df") == 0.048828125);
  CHECK(r.f64("bw") == 200.0);
  CHECK(r.f64("dt") == 1310.72);
  CHECK(r.f64("dm") == 12.5);
  CHECK(r.i64("nbaselines") == 6);
  CHECK(r.i64("nbeams") == 160);
  CHECK(r.i64("nbeamsperhost") == 10);
  CHECK(r.str("isttime") == "05:30:00.250000500");

  const priwo::Coords first = {{"ra", 0.25}, {"dec", -0.5}, {"bmidx", 30}, {"bmsubidx", 3}};
  const priwo::Coords last = {{"ra", 0.3125}, {"dec", -0.5}, {"bmidx", 31}, {"bmsubidx", 3}};
  REQUIRE(r.get("beams"));
  CHECK(std::get<std::vector<priwo::Coords>>(*r.get("beams"))
        == std::vector<priwo::Coords>{first, last});
  REQUIRE(r.get("coords"));
  CHECK(std::get<priwo::Coords>(*r.get("coords")) == last);
}

TEST_CASE("spotlight: a header without beams reads back with none") {
  spotlight::Header h = header();
  h.beams.clear();
  const priwo::Record r = spotlight::parse_hdr(spotlight::format_hdr(h));
  REQUIRE(r.get("beams"));
  CHECK(std::get<std::vector<priwo::Coords>>(*r.get("beams")).empty());
  REQUIRE(r.get("coords"));
  CHECK(std::get<priwo::Coords>(*r.get("coords")).empty());
}

TEST_CASE("spotlight: empty values are written as NA") {
  spotlight::Header h = header();
  h.dm.reset();
  h.nbaselines.reset();
  h.nbeamsperhost.reset();
  const std::string text = spotlight::format_hdr(h);
  CHECK(text.find("De-Disperion DM            = NA\n") != std::string::npos);
  CHECK(text.find("No. of PC Baselines        = NA\n") != std::string::npos);
  CHECK(text.find("Total No. of Beams/host    = NA\n") != std::string::npos);
}

TEST_CASE("spotlight: the bandwidth is the file's own, and text keeps its trailing spaces") {
  spotlight::Header h = header();
  h.bw = 199.5;
  h.gtactitle = "A test ";
  h.istdate = "01/01/2026 ";
  const priwo::Record r = spotlight::parse_hdr(spotlight::format_hdr(h));
  CHECK(r.f64("bw") == 199.5);
  CHECK(r.str("gtactitle") == "A test ");
  CHECK(r.str("istdatetime") == "01/01/2026 05:30:00.250000");
}

TEST_CASE("spotlight: text that would not read back is refused, and nothing is written") {
  for (const char* title : {"Two\nlines", "Two\rlines", "DM = 0"}) {
    CAPTURE(title);
    spotlight::Header h = header();
    h.gtactitle = title;
    const TempFile tmp(".ahdr");
    CHECK_THROWS_AS(spotlight::writehdr(tmp.path, h), priwo::Error);
    CHECK_FALSE(fs::exists(tmp.path));
  }
}

TEST_CASE("spotlight: a Record cannot be written") {
  const TempFile tmp(".ahdr");
  CHECK_THROWS_AS(spotlight::writehdr(tmp.path, priwo::Record{}), priwo::Error);
}
