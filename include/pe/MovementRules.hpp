#pragma once

// Constantes du deplacement, a ajuster ici.
namespace pe::MovementRules {

inline constexpr float kWalkTilesPerSecond = 10.f;  // vitesse de marche : 0,1 s par case
inline constexpr float kWalkAnimationSpeed = 2.f;   // l'animation Walk joue 2x plus vite pendant la marche

} // namespace pe::MovementRules
