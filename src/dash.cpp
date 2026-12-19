#include "dash.h"
#include <windows.h>
#include <cmath>
#include <format>
#include <vector>
#include "core/message_builder.h"
#include "core/strings.h"
#include "gameapi.h"
#include "log.h"
#include "speech.h"
#include "world.h"

namespace gd::dash {
namespace {
using gd::core::DashDir;
using world::Vec3;

// Past every movement skill's reach (the longest leap is 18): the game clamps the aim to the skill's own range along
// the straight line (Character::GetMoveToPoint), so "as far as it goes" needs no range of ours.
constexpr float kAimDistance = 20.0f;
constexpr float kBlockedDistance = 3.0f;   // a landing this close is not worth the cooldown: "blocked", not fired (the game returns your own
                                           // position when nothing is reachable; a 2 u hop against a wall was seen live 2026-12-19)
constexpr float kShortDistance = 8.0f;     // a landing under this is spoken ("moved 4"); the shortest full reach is 13
constexpr float kEnemyRange = 24.0f;       // how far a strike / charge looks for its pack
constexpr float kPackRadius = 5.0f;
constexpr float kCos45 = 0.70710678f;      // the quarter around the pressed direction
constexpr int kPathChecks = 4;             // candidates tried for a path before giving up

gd::core::DashChord g_chord;

struct Pick { unsigned id = 0; std::string name; world::MoveSkill info; bool rune = false; };

// The medal rune if one is worn (its skill record lives under itemskillsgdx2/runes: one medal slot, so one rune),
// else a learned class skill of the same kind: a point-aimed mover (target type 4 with move type 2..5 -- Vire's
// Might; Nullification is a 4 that moves nothing).
bool find_skill(Pick& out) {
  std::vector<gameapi::SkillInfo> all = gameapi::assignable_skills();
  const gameapi::SkillInfo* rune = nullptr;
  for (const gameapi::SkillInfo& s : all) {
    if (s.item_auto || s.record.find("itemskillsgdx2/runes/") == std::string::npos) continue;
    if (!rune || (s.enabled && !rune->enabled)) rune = &s;
  }
  if (rune && world::move_skill(rune->id, out.info)) { out.id = rune->id; out.name = rune->name; out.rune = true; return true; }
  for (const gameapi::SkillInfo& s : all) {
    if (!s.level || s.is_mastery || s.modifier || s.item_auto) continue;
    world::MoveSkill info;
    if (!world::move_skill(s.id, info) || info.target_type != 4 || info.move_type < 2 || info.move_type > 5) continue;
    out.id = s.id; out.name = s.name; out.info = info; out.rune = false;
    return true;
  }
  return false;
}

struct Plan {
  enum Kind { NoSkill, NotReady, NoEnemy, NoPath, Blocked, Strike, Move } kind = NoSkill;
  Pick skill;
  unsigned target = 0;        // Strike
  std::string target_label;
  Vec3 aim;                   // Move
  bool have_landing = false;
  Vec3 landing;
  float distance = 0;         // Move: how far the landing is from the feet
  int candidates = 0;         // Strike: enemies that way
};

Plan plan(DashDir d) {
  Plan p;
  Vec3 me;
  if (!world::in_world() || !world::player_position(me) || !find_skill(p.skill)) return p;
  if (p.skill.info.cooldown > 0) { p.kind = Plan::NotReady; return p; }
  float dx, dz;
  world::screen_dir(d.right, d.up, dx, dz);
  if (p.skill.info.needs_enemy) {
    std::vector<world::ScanItem> foes = world::scan(world::ScanGroup::Enemies, kEnemyRange);
    std::erase_if(foes, [](const world::ScanItem& f) { return f.untargetable; });   // traps: the game refuses the strike anyway
    std::vector<gd::core::XZ> pts;
    for (const world::ScanItem& f : foes) pts.push_back({f.pos.x, f.pos.z});
    std::vector<int> ranked = gd::core::rank_pack_targets(pts, {me.x, me.z}, {dx, dz}, kCos45, kEnemyRange, kPackRadius);
    p.candidates = (int)ranked.size();
    if (ranked.empty()) { p.kind = Plan::NoEnemy; return p; }
    // The game drops a charge silently when it finds no path (Player::CanMoveTo, re_movement_skills.md s.2): take
    // the best candidate the navmesh reaches, so the key is never dead.
    for (int i = 0; i < (int)ranked.size() && i < kPathChecks; ++i) {
      const world::ScanItem& f = foes[ranked[i]];
      std::vector<Vec3> corridor;
      if (!world::find_path_corridor(f.pos, corridor) || corridor.empty()) continue;
      p.kind = Plan::Strike; p.target = f.id; p.target_label = f.label;
      return p;
    }
    p.kind = Plan::NoPath;
    return p;
  }
  // A disengage moves AWAY from its aim point: aim behind, so the key means "go this way" for every skill.
  float sign = p.skill.info.move_type == 5 ? -1.0f : 1.0f;
  p.aim = Vec3{me.x + sign * dx * kAimDistance, me.y, me.z + sign * dz * kAimDistance};
  p.kind = Plan::Move;
  p.have_landing = world::move_skill_landing(p.skill.id, p.aim, p.landing);
  if (p.have_landing) {
    float lx = p.landing.x - me.x, lz = p.landing.z - me.z;
    p.distance = std::sqrt(lx * lx + lz * lz);
    if (p.distance < kBlockedDistance) p.kind = Plan::Blocked;
    else if (lx * dx + lz * dz < 0) log::writef("dash: skill {} ({}) would land BEHIND the pressed direction ({:.1f},{:.1f})", p.skill.id, p.skill.info.cls, lx, lz);
  }
  return p;
}

void go(DashDir d) {
  Plan p = plan(d);
  switch (p.kind) {
    case Plan::NoSkill: speech::speak(strings::kNoMovementSkill, true); return;
    case Plan::NotReady: speech::speak(strings::kMoveNotReady, true); return;
    case Plan::NoEnemy: speech::speak(strings::kNoEnemyThatWay, true); return;
    case Plan::NoPath: speech::speak(strings::kNoPathToEnemy, true); return;
    case Plan::Blocked: speech::speak(strings::kMoveBlocked, true); return;
    default: break;
  }
  bool accepted = false;
  bool sent = world::fire_skill(p.skill.id, p.target, p.aim, &accepted);
  log::writef("dash: {} '{}' dir ({},{}) {} sent={} accepted={}", p.skill.rune ? "rune" : "class skill", p.skill.name, d.right, d.up,
              p.kind == Plan::Strike ? std::format("strike {} '{}'", p.target, p.target_label) : std::format("move {:.1f}{}", p.distance, p.have_landing ? "" : " (no preview)"),
              sent, accepted);
  // Not accepted: the game refused (no energy has the game's own voice line; anything else is rare enough to stay
  // silent rather than guess a reason).
  if (!sent || !accepted) return;
  if (p.kind == Plan::Strike) { if (!p.target_label.empty()) speech::speak(p.target_label, true); return; }
  if (p.have_landing && p.distance < kShortDistance) {
    gd::core::MessageBuilder m;
    strings::push_moved_short(m, p.distance);
    speech::speak(m.build(), true);
  }
}
}  // namespace

void key(gd::core::DashKey k) {
  if (auto d = g_chord.press(k, GetTickCount64())) go(*d);
}
void tick() {
  if (!g_chord.pending()) return;
  if (auto d = g_chord.tick(GetTickCount64())) go(*d);
}
void reset() { g_chord.reset(); }

std::string dump(int right, int up, bool fire) {
  Pick s;
  if (!find_skill(s)) return "no movement skill (no medal rune, no learned point-aimed class mover)\n";
  std::string out = std::format("{} id={} '{}' class={} move_type={} target_type={} cooldown={} needs_enemy={}\n", s.rune ? "rune" : "class skill", s.id, s.name,
                                s.info.cls, s.info.move_type, s.info.target_type, s.info.cooldown, s.info.needs_enemy);
  if (!right && !up) return out;
  DashDir d{right, up};
  Plan p = plan(d);
  static const char* kinds[] = {"no skill", "not ready", "no enemy that way", "no path", "blocked", "strike", "move"};
  Vec3 me{};
  world::player_position(me);
  out += std::format("dir ({},{}) -> {}\n", right, up, kinds[p.kind]);
  if (p.kind == Plan::Strike || p.kind == Plan::NoPath || p.kind == Plan::NoEnemy) out += std::format("  candidates={} target={} '{}'\n", p.candidates, p.target, p.target_label);
  if (p.kind == Plan::Move || p.kind == Plan::Blocked)
    out += std::format("  me {:.2f},{:.2f},{:.2f} aim {:.2f},{:.2f} landing {} distance {:.2f}\n", me.x, me.y, me.z, p.aim.x, p.aim.z,
                       p.have_landing ? std::format("{:.2f},{:.2f},{:.2f}", p.landing.x, p.landing.y, p.landing.z) : std::string("(unreadable)"), p.distance);
  if (fire) { go(d); out += "fired (see the log's dash: lines and /speech)\n"; }
  return out;
}
}  // namespace gd::dash
