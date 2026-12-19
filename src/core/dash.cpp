#include "core/dash.h"
#include <algorithm>
#include <cmath>

namespace gd::core {
namespace {
DashDir dir_of(DashKey k) {
  switch (k) {
    case DashKey::Up: return {0, 1};
    case DashKey::Down: return {0, -1};
    case DashKey::Left: return {-1, 0};
    default: return {1, 0};
  }
}
bool vertical(DashKey k) { return k == DashKey::Up || k == DashKey::Down; }
}  // namespace

std::optional<DashDir> DashChord::press(DashKey key, uint64_t now_ms) {
  if (pending_ && now_ms - at_ms_ <= window_ms_ && vertical(key) != vertical(key_)) {
    DashDir a = dir_of(key_), b = dir_of(key);
    pending_ = false;
    return DashDir{a.right + b.right, a.up + b.up};
  }
  pending_ = true; key_ = key; at_ms_ = now_ms;
  return std::nullopt;
}

std::optional<DashDir> DashChord::tick(uint64_t now_ms) {
  if (!pending_ || now_ms - at_ms_ < window_ms_) return std::nullopt;
  pending_ = false;
  return dir_of(key_);
}

std::vector<int> rank_pack_targets(const std::vector<XZ>& pts, XZ origin, XZ dir, float cos_half, float max_dist, float cluster_radius) {
  struct Cand { int i; float density, dist; };
  std::vector<Cand> cands;
  for (int i = 0; i < (int)pts.size(); ++i) {
    float dx = pts[i].x - origin.x, dz = pts[i].z - origin.z;
    float d = std::sqrt(dx * dx + dz * dz);
    if (d > max_dist) continue;
    // On top of the player there is no bearing: it counts as that way (it is every way).
    if (d > 1e-3f && (dx * dir.x + dz * dir.z) / d < cos_half) continue;
    float density = 0;
    if (cluster_radius > 0) {
      for (int j = 0; j < (int)pts.size(); ++j) {
        if (j == i) continue;
        float ex = pts[j].x - pts[i].x, ez = pts[j].z - pts[i].z;
        float e = std::sqrt(ex * ex + ez * ez);
        if (e < cluster_radius) density += 1.0f - e / cluster_radius;
      }
    }
    cands.push_back({i, density, d});
  }
  std::stable_sort(cands.begin(), cands.end(), [](const Cand& a, const Cand& b) {
    if (std::fabs(a.density - b.density) > 1e-4f) return a.density > b.density;
    return a.dist < b.dist;
  });
  std::vector<int> out;
  for (const Cand& c : cands) out.push_back(c.i);
  return out;
}
}  // namespace gd::core
