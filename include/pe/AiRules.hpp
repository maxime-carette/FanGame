#pragma once

// Constantes du tour ennemi, a ajuster ici.
namespace pe::AiRules {

inline constexpr float kFocusPause = 0.3f; // l'unite est encadree avant de bouger
inline constexpr float kAimPause = 0.4f;   // la cible est encadree avant le coup
inline constexpr int kMaxActionsPerPhase = 64; // garde-fou contre une IA qui ne finirait jamais

} // namespace pe::AiRules
