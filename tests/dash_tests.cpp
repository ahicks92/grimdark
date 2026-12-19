#include <doctest/doctest.h>
#include "core/dash.h"

using namespace gd::core;
// The mod's pinned camera: yaw 0, screen-up = world -z, screen-right = world +x.
static const XZ kUp{0, -1}, kRight{1, 0};
static const float kCos45 = 0.70710678f;

TEST_CASE("a lone movement key fires when its window runs out, not before") {
  DashChord c(50);
  CHECK(!c.press(DashKey::Up, 1000));
  CHECK(!c.tick(1010));
  CHECK(!c.tick(1049));
  auto d = c.tick(1050);
  REQUIRE(d);
  CHECK(d->right == 0);
  CHECK(d->up == 1);
  CHECK(!c.tick(1100));   // fired once
}

TEST_CASE("two keys of different axes inside the window are one diagonal, fired on the second press") {
  DashChord c(50);
  CHECK(!c.press(DashKey::Down, 0));
  auto d = c.press(DashKey::Left, 30);
  REQUIRE(d);
  CHECK(d->right == -1);
  CHECK(d->up == -1);
  CHECK(!c.tick(200));    // nothing left pending
}

TEST_CASE("a second key after the window is its own press") {
  DashChord c(50);
  CHECK(!c.press(DashKey::Up, 0));
  auto first = c.tick(60);
  REQUIRE(first);
  CHECK(first->up == 1);
  CHECK(!c.press(DashKey::Right, 70));
  auto second = c.tick(120);
  REQUIRE(second);
  CHECK(second->right == 1);
  CHECK(second->up == 0);
}

TEST_CASE("a second key on the same axis replaces the first") {
  DashChord c(50);
  CHECK(!c.press(DashKey::Left, 0));
  CHECK(!c.press(DashKey::Right, 20));
  CHECK(!c.tick(60));     // the window restarted at 20
  auto d = c.tick(70);
  REQUIRE(d);
  CHECK(d->right == 1);
}

TEST_CASE("reset drops a pending press") {
  DashChord c(50);
  CHECK(!c.press(DashKey::Up, 0));
  c.reset();
  CHECK(!c.tick(100));
}

TEST_CASE("the pack ranking takes only what is that way and in reach") {
  std::vector<XZ> pts = {{0, -5}, {5, 0}, {0, 5}, {0, -30}, {3, -3.1f}};
  auto r = rank_pack_targets(pts, {0, 0}, kUp, kCos45, 24, 5);
  // Straight up at 5, and the one just inside 45 degrees; not the one to the right, behind, or 30 away.
  REQUIRE(r.size() == 2);
  CHECK(((r[0] == 0 && r[1] == 4) || (r[0] == 4 && r[1] == 0)));
  CHECK(rank_pack_targets(pts, {0, 0}, XZ{-1, 0}, kCos45, 24, 5).empty());
}

TEST_CASE("the middle of a pack beats its near edge, and a pack beats a nearer straggler") {
  // A straggler 4 up; a line of three at 10, 12, 14 up.
  std::vector<XZ> pts = {{0, -4}, {0, -10}, {0, -12}, {0, -14}};
  auto r = rank_pack_targets(pts, {0, 0}, kUp, kCos45, 24, 5);
  REQUIRE(r.size() == 4);
  CHECK(r[0] == 2);       // the middle one
  CHECK(r[1] == 1);       // then the nearer edge (same density as the far edge)
  CHECK(r[2] == 3);
  CHECK(r[3] == 0);       // the straggler last
}

TEST_CASE("pack members outside the cone still count toward the pack") {
  // Two candidates up; the second has friends just outside the cone to its side.
  std::vector<XZ> pts = {{0, -6}, {5, -8}, {8.5f, -8}, {9, -7}};
  auto r = rank_pack_targets(pts, {0, 0}, kUp, kCos45, 24, 5);
  REQUIRE(r.size() == 2);
  CHECK(r[0] == 1);
  CHECK(r[1] == 0);
}

TEST_CASE("with no packs the nearest that way wins, and an enemy on top of the player counts") {
  std::vector<XZ> pts = {{0, -12}, {0, -6}, {0, 0}};
  auto r = rank_pack_targets(pts, {0, 0}, kUp, kCos45, 24, 0);
  REQUIRE(r.size() == 3);
  CHECK(r[0] == 2);
  CHECK(r[1] == 1);
  CHECK(r[2] == 0);
}
