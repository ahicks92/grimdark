#pragma once
// The movement key (docs/controls.md): Ctrl+W/A/S/D fire the character's movement skill -- the Forgotten Gods medal
// rune, else a class skill of the same kind (Vire's Might) -- in that screen direction, two keys for a diagonal. No
// hot slot and no cursor: a point-aimed skill (teleport, leap, rush, disengage) goes as far as the game lets it that
// way, an enemy-aimed one (the strike and charge runes) goes for the pack in that quarter. Mechanics and the RE behind
// it: docs/re_movement_skills.md.
#include <string>
#include "core/dash.h"

namespace gd::dash {
void key(gd::core::DashKey k);   // a press of Ctrl+W/A/S/D (game thread)
void tick();                     // per frame while in the world: fires a lone key once its diagonal window is over
void reset();                    // leaving the world
// dev (/dash): the skill the key would use; with a direction, where it would land or whom it would strike; fire = do it.
std::string dump(int right, int up, bool fire);
}  // namespace gd::dash
