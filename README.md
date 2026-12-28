<div style="font-family:JetBrainsMono Nerd Font">
<div align="center">
<img
    alt="priwo: I/O for common pulsar data formats."
    src=https://raw.githubusercontent.com/astrogewgaw/logos/main/priwo/priwo.png
/>
</div>
<br/>

![License][license-badge]
![C++17][cpp-badge]
![Header-only][header-only-badge]

[![Tests][tests-badge]][tests]

![Stars][stars-badge]
[![Issues][issues-badge]][issues]

[![Gitmoji][gitmoji-badge]][gitmoji]

<div align="justify">

<h2>What is this?</h2>

[**`priwo.cpp`**][priwo.cpp] is a header-only C++17 port of
[**`priwo`**][priwo]. It allows you to read in and write out pulsar data from
the following data formats:

- [**`SIGPROC`**][sigproc] headers,
- [**`PRESTO`**][presto] FFT (`*.fft`) files,
- [**`PRESTO`**][presto] infodata (`*.inf`) files,
- [**`PRESTO`**][presto] folded data (`*.pfd`) files,
- [**`PRESTO`**][presto] time series (`*.dat`) files,
- [**`SIGPROC`**][sigproc] filterbank (`*.fil`) files,
- [**`SIGPROC`**][sigproc] time series (`*.tim`) files,
- [**`PRESTO`**][presto] best pulse profile (`*.bestprof`) files,
- [**`TEMPO`**][tempo] polynomial ephemerides (`*.polycos`) files,
- [**`TEMPO`**][tempo]/[**`TEMPO2`**][tempo2] parameter (`*.par`) files,
- [**`TEMPO`**][tempo]/[**`TEMPO2`**][tempo2] times of arrival (`*.tim`), in
  the Princeton, Parkes, ITOA and `TEMPO2` formats,
- [**`TEMPO`**][tempo] binary residuals (`resid2.tmp`),
- [**`GMRT`**][gmrt] raw data and headers (`*.hdr`, `*.ahdr`; only
  `*.ahdr` can be written),
- **`SPOTLIGHT`** beam headers.

Like `priwo`, its API is deliberately _low-level_. Each function handles a
single file format and takes or returns a plain struct. This allows users to
design arbitrary high-level APIs on top of it. Where `priwo` has a single
dependency, `priwo.cpp` has none: it is a handful of headers that use only the
C++17 standard library. This makes it an ideal choice to drop into your
projects, without worrying about [**dependency hell**][dependency_hell].

`priwo.cpp` implements the same formats, the same way, as
[**`priwo`**][priwo] (Python) and its Rust port, except `PSRFITS`, which only
the Rust port reads. A file written by its format's own tools is written back
exactly as it was read, byte for byte: comments, line endings, the digits of
every value and even padding bytes are kept, and only the lines you change are
reformatted. (Mixed line endings, blank lines between polycos, empty or
differently padded values in `*.inf` files, and unknown lines in GMRT and
SPOTLIGHT headers are not kept.) The
three share their test data, which lives in `priwo`'s `tests/data`, along with
the values every implementation must read from each file. `priwo.cpp` is
tested against them with [**`doctest`**][doctest]. If you find a bug, or would like to suggest
support for any data format(s) I have missed, feel free to open an
[issue][issues].

<h2>Using it</h2>

Every format has its own header. `#include <priwo/priwo.h>` pulls in all of
them.

| Format                       | Header                    | Read           | Write           |
| ---------------------------- | ------------------------- | -------------- | --------------- |
| `SIGPROC` headers            | `priwo/sigproc/hdr.h`     | `readhdr`      | `writehdr`      |
| `SIGPROC` filterbank         | `priwo/sigproc/fil.h`     | `readfil`      | `writefil`      |
| `SIGPROC` time series        | `priwo/sigproc/tim.h`     | `readtim`      | `writetim`      |
| `PRESTO` infodata            | `priwo/presto/inf.h`      | `readinf`      | `writeinf`      |
| `PRESTO` time series         | `priwo/presto/dat.h`      | `readdat`      | `writedat`      |
| `PRESTO` FFT                 | `priwo/presto/fft.h`      | `readfft`      | `writefft`      |
| `PRESTO` folded data         | `priwo/presto/pfd.h`      | `readpfd`      | `writepfd`      |
| `PRESTO` best pulse profile  | `priwo/presto/bestprof.h` | `readbestprof` | `writebestprof` |
| `TEMPO` polynomial ephemeris | `priwo/tempo/polycos.h`   | `readpolycos`  | `writepolycos`  |
| `TEMPO` parameter files      | `priwo/tempo/par.h`       | `readpar`      | `writepar`      |
| `TEMPO` times of arrival     | `priwo/tempo/toas.h`      | `readtim`      | `writetim`      |
| `TEMPO` binary residuals     | `priwo/tempo/residuals.h` | `readresiduals`| `writeresiduals`|
| `GMRT` headers               | `priwo/gmrt/hdr.h`        | `readhdr`, `readahdr` | `writeahdr` |
| `GMRT` raw data              | `priwo/gmrt/raw.h`        | `readraw`      | unsupported     |
| `SPOTLIGHT` headers          | `priwo/spotlight/hdr.h`   | `readhdr`      | `writehdr`      |

```cpp
#include <priwo/priwo.h>

int main() {
  // 1, 2, 4, 8, 16, 32 and 64-bit filterbank data, unpacked and converted to
  // float (or to any other type: priwo::sigproc::readfil<std::uint8_t>).
  auto fil = priwo::sigproc::readfil("obs.fil");
  double fch1 = fil.hdr.fch1.value_or(0.0);  // keys absent from the file are empty
  float x = fil.at(/* sample */ 100, /* channel */ 64);

  // Written back out with the encoding in hdr.nbits; a value that does not
  // fit (here, outside 0-255 or not an integer) throws, and nothing is written.
  fil.hdr.nbits = 8;
  priwo::sigproc::writefil("obs_8bit.fil", fil);

  // A par file, kept line by line: only the edited line is reformatted.
  auto par = priwo::tempo::readpar("psr.par");
  double f0 = par.number("F0").value_or(0.0);
  par.set("DM", "10.25");
  priwo::tempo::writepar("psr_new.par", par);

  // A PRESTO time series, along with its *.inf file.
  auto dat = priwo::presto::readdat("obs_DM10.00.dat");
  double dt = dat.inf.dt;

  // A PRESTO folded data file.
  auto pfd = priwo::presto::readpfd("cand.pfd");
  double bin = pfd.prof(/* part */ 0, /* subband */ 0, /* bin */ 0);
}
```

A few things to keep in mind:

- Readers throw `priwo::Error`, a `std::runtime_error` whose message names
  the offending file, on any failure. This includes truncated data.
- Filterbank data is kept in file order: all channels of sample 0, then all
  channels of sample 1, and so on.
- Writers check everything before writing, and write atomically: on any
  error, the file at the destination is left as it was.
- `SIGPROC` headers remember the order of their keywords and their byte
  order, so reading and writing a file reproduces it exactly.
- `*.pfd` profiles are laid out as `npart × nsub × proflen`, as in `PRESTO`.
  Byte-swapped `*.pfd` files, and older files without a position, are
  detected and read correctly.
- `SPOTLIGHT` headers are read into a `Record`, but written from a
  `priwo::spotlight::Header`. Frequencies are in MHz in both. Text with a `=`
  or a line break is not written, since it could not be read back.
- An integer type that cannot hold a sample exactly, as in
  `readfil<std::uint8_t>` of 16-bit data with a 300 in it, is an error.
- `GMRT` headers give `dt` in microseconds if read from a `*.hdr` file, but in
  **seconds** from a `*.ahdr` file. The `isttime` and `istdatetime` of a
  `*.hdr` file come from its `UTC` line, despite their names.
- A TOA written in another format loses what that format has no place for:
  flags outside `TEMPO2`, DM and phase offsets in it.
- MJDs that need more than a double's precision (TOAs, polyco epochs) are
  `priwo::Mjd`: an integer day and a fraction.

<h2>Installing</h2>

`priwo.cpp` is header-only, so you can simply copy the `include` directory into
your project. If you use CMake, the easiest way is via [**`CPM.cmake`**][cpm]:

```cmake
CPMAddPackage("gh:astrogewgaw/priwo.cpp#main")
target_link_libraries(myapp PRIVATE priwo::priwo)
```

Alternatively, install it:

```bash
cmake -S . -B build -DPRIWO_BUILD_TESTS=OFF
cmake --install build --prefix ~/.local
```

and use it via `find_package`:

```cmake
find_package(priwo REQUIRED)
target_link_libraries(myapp PRIVATE priwo::priwo)
```

<h2>Developing</h2>

The tests are built by default when `priwo.cpp` is the top-level project. They
read the shared test data from `priwo`'s `tests/data`: by default from a
checkout of `priwo` next to this one (`../../py/priwo/tests/data`), or from
wherever `PRIWO_TEST_DATA` points. They need [**`nlohmann/json`**][json],
which CMake fetches for the tests only. With [**`just`**][just]:

```bash
just test       # Configure, build, and run the tests.
just sanitize   # The same, with AddressSanitizer and UBSan.
```

<br/>

</div>

[gitmoji]: https://gitmoji.dev
[gmrt]: http://www.gmrt.ncra.tifr.res.in
[tempo2]: https://bitbucket.org/psrsoft/tempo2
[json]: https://github.com/nlohmann/json
[just]: https://github.com/casey/just
[tempo]: https://tempo.sourceforge.net
[sigproc]: http://sigproc.sourceforge.net
[doctest]: https://github.com/doctest/doctest
[cpm]: https://github.com/cpm-cmake/CPM.cmake
[priwo]: https://github.com/astrogewgaw/priwo
[presto]: https://github.com/scottransom/presto
[priwo.cpp]: https://github.com/astrogewgaw/priwo.cpp
[issues]: https://github.com/astrogewgaw/priwo.cpp/issues
[dependency_hell]: https://en.wikipedia.org/wiki/Dependency_hell
[tests]: https://github.com/astrogewgaw/priwo.cpp/actions/workflows/tests.yml
[tests-badge]: https://img.shields.io/github/actions/workflow/status/astrogewgaw/priwo.cpp/tests.yml?branch=main&style=for-the-badge
[cpp-badge]: https://img.shields.io/badge/C%2B%2B-17-00599C?style=for-the-badge&logo=cplusplus
[header-only-badge]: https://img.shields.io/badge/header--only-yes-brightgreen?style=for-the-badge
[stars-badge]: https://img.shields.io/github/stars/astrogewgaw/priwo.cpp?style=for-the-badge
[issues-badge]: https://img.shields.io/github/issues/astrogewgaw/priwo.cpp?style=for-the-badge
[license-badge]: https://img.shields.io/github/license/astrogewgaw/priwo.cpp?style=for-the-badge
[gitmoji-badge]: https://img.shields.io/badge/gitmoji-%20😜%20😍-FFDD67.svg?style=for-the-badge
