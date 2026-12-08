#pragma once

// Constantes d'equilibrage du combat, a ajuster ici.
namespace pe::CombatRules {

inline constexpr int kPowerDivisor = 10;   // la puissance d'une attaque compte pour puissance / 10
inline constexpr int kTileBonus = 2;       // bonus d'une case Attaque / Att. spe. / Defenses
inline constexpr int kHealPercent = 10;    // case Soin : % des PV max rendus au debut de la phase
inline constexpr int kMinDamage = 1;

} // namespace pe::CombatRules
