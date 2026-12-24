#include <doctest/doctest.h>
#include "core/pcm_trim.h"

using gd::core::trim_silence;
using Pcm = std::vector<float>;

TEST_CASE("silence is cut from both ends and kept inside the line") {
  Pcm p{0, 0.001f, 0.5f, 0, 0, -0.5f, -0.001f, 0, 0};
  trim_silence(p, 0.01f, 0);
  CHECK(p == Pcm{0.5f, 0, 0, -0.5f});
}
TEST_CASE("the pad is kept on each side, clamped to what is there") {
  Pcm p{0, 0, 0, 0.5f, 0};
  trim_silence(p, 0.01f, 2);
  CHECK(p == Pcm{0, 0, 0.5f, 0});
}
TEST_CASE("nothing to trim, all silence and empty are left alone") {
  Pcm loud{0.5f, -0.5f}, quiet{0, 0, 0}, empty;
  trim_silence(loud, 0.01f, 4); trim_silence(quiet, 0.01f, 0); trim_silence(empty, 0.01f, 4);
  CHECK(loud == Pcm{0.5f, -0.5f});
  CHECK(quiet.size() == 3);
  CHECK(empty.empty());
}
