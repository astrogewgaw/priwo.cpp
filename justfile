alias b := build
alias t := test
alias c := clean
alias l := lint

# List available commands.
default:
  @just --choose

# Configure and build the library and its tests.
@build:
  cmake -S . -B build -DCMAKE_CXX_FLAGS="-Wall -Wextra -Werror"
  cmake --build build -j`nproc`

# Build and run the tests.
@test: build
  ctest --test-dir build --output-on-failure

# Check style: clang-format and clang-tidy, with the same clang-tidy checks as
# the Python priwo. clang-tidy checks every header through the tests and the
# self-containment sources.
@lint: build
  clang-format --dry-run --Werror include/priwo/*.h include/priwo/*/*.h tests/*.cc tests/*.h
  clang-tidy -p build --quiet tests/*.cc build/tests/selfcontained/*.cc

# Build and run the tests with AddressSanitizer and UBSan.
@sanitize:
  cmake -S . -B build-asan -DCMAKE_CXX_FLAGS="-Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer"
  cmake --build build-asan -j`nproc`
  ctest --test-dir build-asan --output-on-failure

# Install the headers and CMake package files under PREFIX.
@install prefix="/usr/local": build
  cmake --install build --prefix {{prefix}}

# Clean up.
@clean:
  echo "Cleaning..."
  rm -rf build build-asan .cache
