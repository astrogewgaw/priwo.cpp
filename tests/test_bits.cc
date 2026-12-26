#include <doctest/doctest.h>
#include <priwo/bits.h>

#include <cstdint>
#include <vector>

using priwo::BitOrder;

TEST_CASE("unpack: bit orders") {
  const std::vector<std::uint8_t> in{0b10110001};
  CHECK(priwo::unpack(in, 1) == std::vector<std::uint8_t>{1, 0, 0, 0, 1, 1, 0, 1});
  CHECK(priwo::unpack(in, 1, BitOrder::big) == std::vector<std::uint8_t>{1, 0, 1, 1, 0, 0, 0, 1});
  CHECK(priwo::unpack(in, 2) == std::vector<std::uint8_t>{1, 0, 3, 2});
  CHECK(priwo::unpack(in, 2, BitOrder::big) == std::vector<std::uint8_t>{2, 3, 0, 1});
  CHECK(priwo::unpack(in, 4) == std::vector<std::uint8_t>{1, 11});
  CHECK(priwo::unpack(in, 4, BitOrder::big) == std::vector<std::uint8_t>{11, 1});
}

TEST_CASE("pack inverts unpack") {
  std::vector<std::uint8_t> in;
  in.reserve(256);
  for (int i = 0; i < 256; ++i) in.push_back(static_cast<std::uint8_t>(i));
  for (std::size_t nbits : {1, 2, 4}) {
    for (auto order : {BitOrder::little, BitOrder::big}) {
      CAPTURE(nbits);
      CHECK(priwo::pack(priwo::unpack(in, nbits, order), nbits, order) == in);
    }
  }
}

TEST_CASE("pack/unpack reject bad arguments") {
  const std::vector<std::uint8_t> in(3);
  CHECK_THROWS_AS(priwo::unpack(in, 3), std::invalid_argument);
  CHECK_THROWS_AS(priwo::pack(in, 8), std::invalid_argument);
  CHECK_THROWS_AS(priwo::pack(in, 1), std::invalid_argument);  // 3 is not a multiple of 8
}
