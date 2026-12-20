#pragma once
// The movement key's arithmetic (Ctrl+W/A/S/D, src/dash.cpp; docs/controls.md): which of the eight directions a press
// means, and which enemy a strike / charge skill goes for. Engine-free.
#include <cstdint>
#include <optional>
#include <vector>
#include "core/cursor_step.h"

namespace gd::core {
enum class DashKey { Up, Down, Left, Right };   // W S A D
struct DashDir { int right = 0, up = 0; };      // each -1, 0 or +1 in screen terms; never both 0 when returned

// Two keys of different axes pressed within the window are one diagonal; a lone key fires when the window runs out.
// That window is the key's only latency, so it is short. A second key on the SAME axis replaces the first.
class DashChord {
 public:
  explicit DashChord(uint64_t window_ms = 50) : window_ms_(window_ms) {}
  // A press. Returns the diagonal to fire now when it completes one, else nothing (the press is pending).
  std::optional<DashDir> press(DashKey key, uint64_t now_ms);
  // Per frame. Returns the pending single direction once its window has run out.
  std::optional<DashDir> tick(uint64_t now_ms);
  void reset() { pending_ = false; }
  bool pending() const { return pending_; }

 private:
  uint64_t window_ms_;
  bool pending_ = false;
  DashKey key_ = DashKey::Up;
  uint64_t at_ms_ = 0;
};

// The enemies a strike / charge may go for when the player presses a direction, best first: those within max_dist
// of the origin and inside the cone around `dir` (unit; cos_half = cosine of the cone's half angle), ordered by how
// deep in a pack they stand -- the sum over every OTHER point within cluster_radius of (1 - distance /
// cluster_radius), points outside the cone included, so the middle of a pack beats its near edge and a pack beats a
// straggler. Ties go to the nearer. Indices into pts; empty when nothing is that way.
std::vector<int> rank_pack_targets(const std::vector<XZ>& pts, XZ origin, XZ dir, float cos_half, float max_dist, float cluster_radius);
}  // namespace gd::core
