// Conformance with the Python and Rust priwo.
//
// Every file in the shared test data (the Python priwo's tests/data) has an
// expected-values file in tests/data/expected, written in terms of the Python
// priwo's dictionary keys. This test builds the same record from the C++
// types, compares the two, and checks that every file round-trips byte for
// byte. GMRT headers are the exception, since they are only read.

#include <doctest/doctest.h>
#include <priwo/priwo.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <nlohmann/json.hpp>
#include <string>
#include <type_traits>
#include <variant>
#include <vector>

#include "common.h"
#include "sha256.h"

using nlohmann::json;
using namespace priwo;

namespace {

  /// TOA files longer than this are summarised rather than listed in full.
  constexpr std::size_t max_listed_toas = 100;

  template <typename T> void put_le(Sha256& h, T v) {
    std::array<unsigned char, sizeof(T)> b{};
    std::memcpy(b.data(), &v, sizeof(T));
    if (detail::native_endian() == Endian::big) std::reverse(b.begin(), b.end());
    h.update(b.data(), b.size());
  }

  /// Describes samples given in file order as type T: dtype, shape, hash and
  /// the first four values.
  template <typename T, typename Container> json describe(const std::string& dtype,
                                                          const std::vector<std::size_t>& shape,
                                                          const Container& samples) {
    Sha256 h;
    json first = json::array();
    std::size_t i = 0;
    for (const auto& s : samples) {
      const T v = static_cast<T>(s);
      if (i++ < 4) {
        if constexpr (std::is_floating_point_v<T>) {
          first.push_back(static_cast<double>(v));
        } else {
          first.push_back(static_cast<std::int64_t>(v));
        }
      }
      put_le(h, v);
    }
    return {{"dtype", dtype}, {"shape", shape}, {"sha256", h.hex()}, {"first", first}};
  }

  const char* endian_name(Endian e) { return e == Endian::little ? "little" : "big"; }

  template <typename T> void put_opt(json& m, const char* key, const std::optional<T>& v) {
    if (v) m[key] = *v;
  }

  json header(const sigproc::Header& h) {
    json m = json::object();
    put_opt(m, "filename", h.filename);
    put_opt(m, "telescope_id", h.telescope_id);
    put_opt(m, "telescope", h.telescope);
    put_opt(m, "machine_id", h.machine_id);
    put_opt(m, "machine", h.machine);
    put_opt(m, "data_type", h.data_type);
    put_opt(m, "rawdatafile", h.rawdatafile);
    put_opt(m, "source_name", h.source_name);
    put_opt(m, "barycentric", h.barycentric);
    put_opt(m, "pulsarcentric", h.pulsarcentric);
    put_opt(m, "az_start", h.az_start);
    put_opt(m, "za_start", h.za_start);
    put_opt(m, "src_raj", h.src_raj);
    put_opt(m, "src_dej", h.src_dej);
    put_opt(m, "tstart", h.tstart);
    put_opt(m, "tsamp", h.tsamp);
    put_opt(m, "nbits", h.nbits);
    put_opt(m, "nsamples", h.nsamples);
    put_opt(m, "fch1", h.fch1);
    put_opt(m, "foff", h.foff);
    put_opt(m, "fchannel", h.fchannel);
    put_opt(m, "nchans", h.nchans);
    put_opt(m, "nifs", h.nifs);
    put_opt(m, "refdm", h.refdm);
    put_opt(m, "flux", h.flux);
    put_opt(m, "period", h.period);
    put_opt(m, "nbeams", h.nbeams);
    put_opt(m, "ibeam", h.ibeam);
    put_opt(m, "hdrlen", h.hdrlen);
    put_opt(m, "pb", h.pb);
    put_opt(m, "ecc", h.ecc);
    put_opt(m, "asini", h.asini);
    put_opt(m, "orig_hdrlen", h.orig_hdrlen);
    put_opt(m, "new_hdrlen", h.new_hdrlen);
    put_opt(m, "sampsize", h.sampsize);
    put_opt(m, "bandwidth", h.bandwidth);
    put_opt(m, "fbottom", h.fbottom);
    put_opt(m, "ftop", h.ftop);
    put_opt(m, "obs_date", h.obs_date);
    put_opt(m, "obs_time", h.obs_time);
    put_opt(m, "accel", h.accel);
    put_opt(m, "nbins", h.nbins);
    put_opt(m, "npuls", h.npuls);
    if (h.signedints) m["signed"] = *h.signedints ? 1 : 0;
    put_opt(m, "frequency_table", h.frequency_table);
    m["endian"] = endian_name(h.endian);
    m["size"] = h.size;
    return m;
  }

  /// The samples of SIGPROC data, described with their on-disk dtype.
  json samples(const sigproc::Header& h, const std::vector<double>& data,
               const std::vector<std::size_t>& shape) {
    const int nbits = h.nbits.value_or(8);
    const bool is_signed = h.signedints.value_or(false);
    if (nbits <= 8) {
      return is_signed ? describe<std::int8_t>("int8", shape, data)
                       : describe<std::uint8_t>("uint8", shape, data);
    }
    if (nbits == 16) {
      return is_signed ? describe<std::int16_t>("int16", shape, data)
                       : describe<std::uint16_t>("uint16", shape, data);
    }
    if (nbits == 32) return describe<float>("float32", shape, data);
    return describe<double>("float64", shape, data);
  }

  json inf_values(const presto::Inf& inf) {
    json m = json::object();
    m["filename"] = inf.name;
    m["telescope"] = inf.telescope;
    if (!inf.is_fake()) {
      m["instrument"] = inf.instrument;
      m["object"] = inf.object;
      m["ra"] = inf.ra;
      m["dec"] = inf.dec;
      m["observer"] = inf.observer;
      m["mjdi"] = inf.mjd_i;
      m["mjdf"] = inf.mjd_f;
      m["barycentered"] = inf.bary;
    }
    m["nsamples"] = inf.nsamples;
    m["samptime"] = inf.dt;
    if (!inf.band.empty()) {
      m["emband"] = inf.band;
      if (inf.band == "Radio") {
        m["beamdiam"] = inf.fov;
        m["dm"] = inf.dm;
        m["cfreq"] = inf.freq;
        m["bw"] = inf.freqband;
        m["nchannels"] = inf.num_chan;
        m["chanwidth"] = inf.chan_wid;
      } else if (inf.band == "X-ray" || inf.band == "Gamma") {
        m["fov"] = inf.fov;
        m["cE"] = inf.energy;
        m["bpE"] = inf.energyband;
      } else {
        m["filter"] = inf.filt;
        m["fov"] = inf.fov;
        m["cwaveln"] = inf.wavelen;
        m["bandpass"] = inf.waveband;
      }
    }
    m["analyst"] = inf.analyzer;
    json onoffs = json::array();
    for (const auto& [a, b] : inf.onoff) onoffs.push_back({a, b});
    m["onoffs"] = onoffs;
    m["notes"] = inf.notes;
    m["legacy_labels"] = inf.legacy_labels;
    m["crlf"] = inf.crlf;
    return m;
  }

  json position(const presto::Position& p, bool fold) {
    const char* a = fold ? "f" : "p";
    const char* b = fold ? "fd" : "pd";
    const char* c = fold ? "fdd" : "pdd";
    return {{"power", static_cast<double>(p.pow)}, {a, p.p1}, {b, p.p2}, {c, p.p3}};
  }

  json f64s(const std::vector<double>& v, const std::vector<std::size_t>& shape) {
    return describe<double>("float64", shape, v);
  }

  json pfd_values(const presto::Pfd& p) {
    const auto npart = static_cast<std::size_t>(p.npart);
    const auto nsub = static_cast<std::size_t>(p.nsub);
    const auto nbins = static_cast<std::size_t>(p.proflen);
    const auto& o = p.orb;
    return {
        {"ndms", p.dms.size()},
        {"nperiods", p.periods.size()},
        {"npdots", p.pdots.size()},
        {"nsub", p.nsub},
        {"npart", p.npart},
        {"nbins", p.proflen},
        {"nchan", p.numchan},
        {"pstep", p.pstep},
        {"pdstep", p.pdstep},
        {"dmstep", p.dmstep},
        {"ndmfact", p.ndmfact},
        {"npfact", p.npfact},
        {"filename", p.filenm},
        {"candname", p.candnm},
        {"telescope", p.telescope},
        {"pgdev", p.pgdev},
        {"ra", p.rastr},
        {"dec", p.decstr},
        {"tsamp", p.dt},
        {"startT", p.start_t},
        {"endT", p.end_t},
        {"tepoch", p.tepoch},
        {"bepoch", p.bepoch},
        {"avgvoverc", p.avgvoverc},
        {"lofreq", p.lofreq},
        {"chanwid", p.chan_wid},
        {"bestdm", p.bestdm},
        {"topo", position(p.topo, false)},
        {"bary", position(p.bary, false)},
        {"fold", position(p.fold, true)},
        {"orbital",
         {{"p", o.p}, {"e", o.e}, {"x", o.x}, {"w", o.w}, {"t", o.t}, {"pd", o.pd}, {"wd", o.wd}}},
        {"dms", f64s(p.dms, {p.dms.size()})},
        {"periods", f64s(p.periods, {p.periods.size()})},
        {"pdots", f64s(p.pdots, {p.pdots.size()})},
        {"profs", f64s(p.rawfolds, {npart, nsub, nbins})},
        {"stats", f64s(p.stats, {npart, nsub, std::size_t{presto::Pfd::nstats}})},
        {"endian", endian_name(p.endian)},
    };
  }

  const char* tim_format(tempo::TimFormat f) {
    switch (f) {
      case tempo::TimFormat::tempo2:
        return "tempo2";
      case tempo::TimFormat::princeton:
        return "princeton";
      case tempo::TimFormat::parkes:
        return "parkes";
      case tempo::TimFormat::itoa:
        return "itoa";
    }
    return "";
  }

  template <typename T> json opt(const std::optional<T>& v) { return v ? json(*v) : json(nullptr); }

  json toa(const tempo::Toa& t) {
    json flags = json::array();
    for (const auto& [k, v] : t.flags) flags.push_back({k, v});
    return {{"format", tim_format(t.format)},
            {"name", t.name},
            {"freq", t.freq},
            {"toamjdi", t.mjd.day},
            {"toamjdf", t.mjd.frac},
            {"toaerr", t.error},
            {"obs", t.site},
            {"dm", opt(t.dm_offset)},
            {"phase", opt(t.phase_offset)},
            {"decimals", t.mjd_decimals},
            {"flags", flags}};
  }

  json toas_values(const tempo::TimFile& tim) {
    json others = json::array();
    for (std::size_t i = 0; i < tim.lines.size(); ++i) {
      const auto& l = tim.lines[i];
      const char* kind = nullptr;
      switch (l.kind) {
        case tempo::TimLine::Kind::toa:
          continue;
        case tempo::TimLine::Kind::command:
          kind = "command";
          break;
        case tempo::TimLine::Kind::comment:
          kind = "comment";
          break;
        case tempo::TimLine::Kind::blank:
          kind = "blank";
          break;
      }
      others.push_back({i, kind, l.text});
    }
    const auto found = tim.toas();
    json v = {{"nlines", tim.lines.size()},
              {"crlf", tim.style.crlf},
              {"final_newline", tim.style.final_newline},
              {"others", others},
              {"ntoas", found.size()}};
    auto list = [&](std::size_t a, std::size_t b) {
      json out = json::array();
      for (std::size_t i = a; i < b; ++i) out.push_back(toa(*found[i]));
      return out;
    };
    if (found.size() <= max_listed_toas) {
      v["toas"] = list(0, found.size());
    } else {
      double freq = 0, err = 0, day = 0, frac = 0;
      for (const auto* t : found) {
        freq += t->freq;
        err += t->error;
        day += static_cast<double>(t->mjd.day);
        frac += t->mjd.frac;
      }
      v["first"] = list(0, 3);
      v["last"] = list(found.size() - 3, found.size());
      v["sums"] = {{"freq", freq}, {"toaerr", err}, {"toamjdi", day}, {"toamjdf", frac}};
    }
    return v;
  }

  json par_values(const tempo::ParFile& p) {
    json lines = json::array();
    for (const auto& l : p.lines) {
      if (l.kind == tempo::ParLine::Kind::param) {
        const auto& q = l.param;
        lines.push_back({{"kind", "param"},
                         {"name", q.name},
                         {"selector", q.selector},
                         {"value", q.value},
                         {"fit", opt(q.fit)},
                         {"err", opt(q.err)},
                         {"extra", q.extra}});
      } else {
        lines.push_back({{"kind", l.kind == tempo::ParLine::Kind::comment ? "comment" : "blank"},
                         {"text", l.text}});
      }
    }
    return {{"lines", lines}, {"crlf", p.style.crlf}, {"final_newline", p.style.final_newline}};
  }

  json polycos_values(const tempo::Polycos& p) {
    json blocks = json::array();
    for (const auto& b : p.blocks) {
      blocks.push_back({{"psr", b.psr},
                        {"date", b.date},
                        {"utc", b.utc},
                        {"tmidi", b.tmid.day},
                        {"tmidf", b.tmid.frac},
                        {"dm", b.dm},
                        {"doppler", opt(b.doppler)},
                        {"log10rms", opt(b.log10rms)},
                        {"refphzi", b.rphase.day},
                        {"refphzf", b.rphase.frac},
                        {"f0", b.f0},
                        {"obs", b.site},
                        {"dataspan", b.span},
                        {"obsfreq", b.obsfreq},
                        {"binphz", opt(b.binphase)},
                        {"binfreq", opt(b.binfreq)},
                        {"coeffs", b.coeffs}});
    }
    return {{"crlf", p.style.crlf}, {"final_newline", p.style.final_newline}, {"blocks", blocks}};
  }

  json residuals_values(const tempo::Residuals& r) {
    json first = json::object(), sums = json::object();
    const std::array<std::pair<const char*, double tempo::Residual::*>, 9> cols = {{
        {"barytoas", &tempo::Residual::bat},
        {"postfitphz", &tempo::Residual::postfit},
        {"postfittime", &tempo::Residual::postfit_s},
        {"orbitphz", &tempo::Residual::orbphase},
        {"baryfreq", &tempo::Residual::barfreq},
        {"weight", &tempo::Residual::weight},
        {"uncertainty", &tempo::Residual::error},
        {"prefitphz", &tempo::Residual::prefit},
        {"ddm", &tempo::Residual::ddm},
    }};
    for (const auto& [name, member] : cols) {
      const double scale = std::strcmp(name, "uncertainty") == 0 ? 1e-6 : 1.0;
      double sum = 0.0;
      for (const auto& row : r.rows) sum += scale == 1.0 ? row.*member : row.*member * scale;
      first[name] = scale == 1.0 ? r.rows[0].*member : r.rows[0].*member * scale;
      sums[name] = sum;
    }
    return {{"endian", endian_name(r.endian)},
            {"markersize", r.marker},
            {"ntoas", r.rows.size()},
            {"first", first},
            {"sums", sums}};
  }

  json value_json(const Value& value) {
    return std::visit(
        [](const auto& v) -> json {
          using T = std::decay_t<decltype(v)>;
          if constexpr (std::is_same_v<T, std::monostate>) {
            return nullptr;
          } else if constexpr (std::is_same_v<T, Coords>) {
            json m = json::object();
            for (const auto& [name, number] : v) m[name] = number;
            return m;
          } else if constexpr (std::is_same_v<T, std::vector<Coords>>) {
            json m = json::array();
            for (const auto& coords : v) m.push_back(value_json(coords));
            return m;
          } else {
            return v;
          }
        },
        value);
  }

  json record_values(const Record& r) {
    json m = json::object();
    for (const auto& [key, value] : r.fields) m[key] = value_json(value);
    return m;
  }

  std::uint32_t mask_bits(const Record& r, const char* key) {
    std::uint32_t mask = 0;
    for (const bool bit : std::get<std::vector<bool>>(*r.get(key))) {
      mask = (mask << 1U) | (bit ? 1U : 0U);
    }
    return mask;
  }

  /// The Header that writes a Record back. All the shared files have every key.
  spotlight::Header spotlight_header(const Record& r) {
    const auto text = [&](const char* key) { return r.str(key).value(); };
    const auto integer = [&](const char* key) { return r.i64(key).value(); };
    const auto number = [&](const char* key) { return r.f64(key).value(); };
    spotlight::Header h;
    h.fname = text("fname");
    h.beamid = integer("beamid");
    h.hostid = integer("hostid");
    h.hostname = text("hostname");
    h.gtaccode = text("gtaccode");
    h.observer = text("observer");
    h.gtactitle = text("gtactitle");
    h.source = text("source");
    h.ra = number("ra");
    h.dec = number("dec");
    h.nf = integer("nf");
    h.bw = number("bw");
    h.f0 = number("f0");
    h.df = r.f64("fh") == r.f64("f0") ? -number("df") : number("df");
    h.dt = number("dt");
    h.mask_x = mask_bits(r, "maskX");
    h.ant_x = std::get<std::vector<std::string>>(*r.get("antX"));
    h.mask_y = mask_bits(r, "maskY");
    h.ant_y = std::get<std::vector<std::string>>(*r.get("antY"));
    h.beammode = text("beammode");
    h.npol = integer("npol");
    h.nbits = integer("nbits");
    h.dm = r.f64("dm");
    h.nbaselines = r.i64("nbaselines");
    h.nbeams = integer("nbeams");
    h.nbeamsperhost = r.i64("nbeamsperhost");
    for (const Coords& c : std::get<std::vector<Coords>>(*r.get("beams"))) {
      h.beams.push_back({c[0].second, c[1].second, static_cast<std::int64_t>(c[2].second),
                         static_cast<std::int64_t>(c[3].second)});
    }
    h.istdate = text("istdate");
    h.isttime = text("isttime");
    return h;
  }

  /// The C++ record for a test file; writes it back to `out`.
  json record(const fs::path& path, const std::string& format, const fs::path& out) {
    if (format == "sigproc.fil") {
      const auto f = sigproc::readfil<double>(path);
      sigproc::writefil(out, f);
      const std::size_t rows = f.nchans() * f.nifs();
      return {{"header", header(f.hdr)}, {"data", samples(f.hdr, f.data, {rows, f.nsamples()})}};
    }
    if (format == "sigproc.tim") {
      const auto t = sigproc::readtim<double>(path);
      sigproc::writetim(out, t);
      return {{"header", header(t.hdr)}, {"data", samples(t.hdr, t.data, {t.data.size()})}};
    }
    if (format == "presto.inf") {
      const auto inf = presto::readinf(path);
      presto::writeinf(out, inf);
      return inf_values(inf);
    }
    if (format == "presto.dat") {
      const auto d = presto::readdat(path);
      presto::writedat(out, d);
      return {{"nsamples", d.inf.nsamples},
              {"data", describe<float>("float32", {d.data.size()}, d.data)}};
    }
    if (format == "presto.fft") {
      const auto f = presto::readfft(path);
      presto::writefft(out, f);
      std::vector<float> flat;
      for (const auto& c : f.data) {
        flat.push_back(c.real());
        flat.push_back(c.imag());
      }
      json v = describe<float>("complex64", {f.data.size()}, flat);
      json pairs = json::array();
      for (std::size_t i = 0; i < 8 && i < flat.size(); ++i) {
        pairs.push_back(static_cast<double>(flat[i]));
      }
      v["first"] = pairs;
      return {{"nsamples", f.inf.nsamples}, {"data", v}};
    }
    if (format == "presto.pfd") {
      const auto p = presto::readpfd(path);
      presto::writepfd(out, p);
      return pfd_values(p);
    }
    if (format == "presto.bestprof") {
      const auto b = presto::readbestprof(path);
      presto::writebestprof(out, b);
      json entries = json::array();
      for (const auto& e : b.header) entries.push_back({e.key, std::string(1, e.sep), e.value});
      return {{"header", entries},
              {"crlf", b.crlf},
              {"profile", describe<double>("float64", {b.data.size()}, b.data)}};
    }
    if (format == "timing.par") {
      const auto p = tempo::readpar(path);
      tempo::writepar(out, p);
      return par_values(p);
    }
    if (format == "timing.toas") {
      const auto t = tempo::readtim(path);
      tempo::writetim(out, t);
      return toas_values(t);
    }
    if (format == "timing.polycos") {
      const auto p = tempo::readpolycos(path);
      tempo::writepolycos(out, p);
      return polycos_values(p);
    }
    if (format == "timing.residuals") {
      const auto r = tempo::readresiduals(path);
      tempo::writeresiduals(out, r);
      return residuals_values(r);
    }
    if (format == "gmrt.ahdr") return record_values(gmrt::readahdr(path));
    if (format == "spotlight.hdr") {
      const Record r = spotlight::readhdr(path);
      spotlight::writehdr(out, spotlight_header(r));
      return record_values(r);
    }
    FAIL("unknown format " << format);
    return {};
  }

  /// Compares JSON values: objects regardless of key order, integers and
  /// floats by value but never with each other, NaN equal to NaN.
  void same(const json& a, const json& b, const std::string& at, std::vector<std::string>& errs) {
    if (a.is_object() && b.is_object()) {
      std::vector<std::string> ka, kb;
      for (const auto& [k, v] : a.items()) ka.push_back(k);
      for (const auto& [k, v] : b.items()) kb.push_back(k);
      std::sort(ka.begin(), ka.end());
      std::sort(kb.begin(), kb.end());
      if (ka != kb) {
        std::string message = at;
        message += ": keys differ: ";
        message += json(ka).dump();
        message += " != ";
        message += json(kb).dump();
        errs.push_back(message);
        return;
      }
      for (const auto& k : ka) {
        std::string where = at;
        where += '.';
        where += k;
        same(a[k], b[k], where, errs);
      }
      return;
    }
    if (a.is_array() && b.is_array()) {
      if (a.size() != b.size()) {
        errs.push_back(at + ": length " + std::to_string(a.size())
                       + " != " + std::to_string(b.size()));
        return;
      }
      for (std::size_t i = 0; i < a.size(); ++i) {
        same(a[i], b[i], at + "[" + std::to_string(i) + "]", errs);
      }
      return;
    }
    if (a.is_number() && b.is_number()) {
      bool equal = false;
      if (a.is_number_float() && b.is_number_float()) {
        const double x = a.get<double>(), y = b.get<double>();
        equal = x == y || (std::isnan(x) && std::isnan(y));
      } else if (!a.is_number_float() && !b.is_number_float()) {
        // Compare as integers: unsigned if either is, after ruling out a
        // negative signed value.
        if (a.is_number_unsigned() == b.is_number_unsigned()) {
          equal = a.is_number_unsigned() ? a.get<std::uint64_t>() == b.get<std::uint64_t>()
                                         : a.get<std::int64_t>() == b.get<std::int64_t>();
        } else {
          const json& s = a.is_number_unsigned() ? b : a;  // The signed one.
          const json& u = a.is_number_unsigned() ? a : b;
          equal = s.get<std::int64_t>() >= 0
                  && static_cast<std::uint64_t>(s.get<std::int64_t>()) == u.get<std::uint64_t>();
        }
      }
      if (!equal) errs.push_back(at + ": " + a.dump() + " != " + b.dump());
      return;
    }
    if (a != b) errs.push_back(at + ": " + a.dump() + " != " + b.dump());
  }

  std::vector<std::string> data_files() {
    std::vector<std::string> names;
    for (const auto& e : fs::directory_iterator(datafile(""))) {
      if (e.is_regular_file()) names.push_back(e.path().filename().string());
    }
    std::sort(names.begin(), names.end());
    return names;
  }

}  // namespace

TEST_CASE("every shared test file matches its expected values and round-trips") {
  const auto names = data_files();
  REQUIRE(!names.empty());
  for (const auto& name : names) {
    CAPTURE(name);
    const fs::path expected_path = datafile("expected") / (name + ".json");
    REQUIRE_MESSAGE(fs::exists(expected_path), "no expected values for " << name);
    const json expected = json::parse(read_bytes(expected_path));
    TempFile out("_" + name);
    // .dat and .fft files are written with an .inf file next to them.
    TempFile out_inf("_" + fs::path(name).stem().string() + ".inf");
    fs::path target = out.path;
    if (name.size() > 4
        && (name.substr(name.size() - 4) == ".dat" || name.substr(name.size() - 4) == ".fft")) {
      target = fs::path(out_inf.path).replace_extension(fs::path(name).extension());
    }
    const json actual = record(datafile(name), expected["format"].get<std::string>(), target);
    std::vector<std::string> errs;
    same(expected["values"], actual, name, errs);
    for (const auto& e : errs) ADD_FAIL_CHECK_AT(__FILE__, __LINE__, e);
    // GMRT headers are only read: there is no C++ writer for them yet.
    if (expected["format"] != "gmrt.ahdr") {
      CHECK_MESSAGE(read_bytes(target) == read_bytes(datafile(name)),
                    name << ": not byte-identical when written back");
    }
    if (target != out.path) {
      std::error_code ec;
      fs::remove(target, ec);
    }
  }
}
