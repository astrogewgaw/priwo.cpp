# priwo

A header-only C++17 library for reading and writing the data formats used in
pulsar and FRB analysis.

| Format | Header | Read | Write |
|---|---|---|---|
| SIGPROC header | `priwo/sigproc/hdr.h` | `readhdr` | `writehdr` |
| SIGPROC filterbank (`.fil`, 1/2/4/8/16/32-bit) | `priwo/sigproc/fil.h` | `readfil` | `writefil` |
| SIGPROC time series (`.tim`) | `priwo/sigproc/tim.h` | `readtim` | `writetim` |
| PRESTO metadata (`.inf`) | `priwo/presto/inf.h` | `readinf` | `writeinf` |
| PRESTO time series (`.dat` + `.inf`) | `priwo/presto/dat.h` | `readdat` | `writedat` |
| PRESTO Fourier transform (`.fft` + `.inf`) | `priwo/presto/fft.h` | `readfft` | `writefft` |
| PRESTO folds (`.pfd`) | `priwo/presto/pfd.h` | `readpfd` | `writepfd` |
| PRESTO best profiles (`.bestprof`) | `priwo/presto/bestprof.h` | `readbestprof` | `writebestprof` |
| TEMPO polycos | `priwo/tempo/polycos.h` | `readpolycos` | `writepolycos` |

`#include <priwo/priwo.h>` pulls in everything.

## Usage

```cpp
#include <priwo/priwo.h>

int main() {
  // Filterbank data, unpacked and converted to float (or any T: readfil<std::uint8_t>).
  auto fil = priwo::sigproc::readfil("obs.fil");
  double fch1 = fil.hdr.fch1.value_or(0.0);   // absent header keys are empty optionals
  float x = fil.at(/*sample*/ 100, /*channel*/ 64);

  // Written back with the encoding in hdr.nbits (integer encodings round and saturate).
  fil.hdr.nbits = 8;
  priwo::sigproc::writefil("obs_8bit.fil", fil);

  // A PRESTO time series and its .inf file.
  auto dat = priwo::presto::readdat("obs_DM10.00.dat");
  double dt = dat.inf.dt;

  auto pfd = priwo::presto::readpfd("cand.pfd");
  double first = pfd.prof(/*part*/ 0, /*subband*/ 0, /*bin*/ 0);
}
```

Readers return plain structs by value and throw `priwo::Error` (a
`std::runtime_error` whose message names the file) on failure.

Filterbank data are kept in file order (time-major: all channels of sample 0,
then all of sample 1, ...). `.pfd` profiles are `npart x nsub x proflen`, as in
PRESTO.

## Using it from CMake

With [CPM.cmake](https://github.com/cpm-cmake/CPM.cmake):

```cmake
CPMAddPackage("gh:astrogewgaw/priwo.cpp#main")
target_link_libraries(myapp PRIVATE priwo::priwo)
```

Or install it and use `find_package`:

```sh
cmake -S . -B build -DPRIWO_BUILD_TESTS=OFF
cmake --install build --prefix ~/.local
```

```cmake
find_package(priwo REQUIRED)
target_link_libraries(myapp PRIVATE priwo::priwo)
```

## Development

Tests use [doctest](https://github.com/doctest/doctest) and are built by
default when priwo is the top-level project.

```sh
just test       # configure, build, run the tests
just sanitize   # the same under AddressSanitizer + UBSan
```

## License

MIT.
