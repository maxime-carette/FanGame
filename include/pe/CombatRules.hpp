#pragma once

// Constantes d'equilibrage du combat, a ajuster ici.
namespace pe::CombatRules {

inline constexpr float kSameTypeBonus = 1.5f; // attaque du meme type que le pokemon : degats x1.5
inline constexpr int kTileBonus = 2;       // bonus d'une case Attaque / Att. spe. / Defenses
inline constexpr int kHealPercent = 10;    // case Soin : % des PV max rendus au debut de la phase
inline constexpr int kMinDamage = 1;       // sauf attaque sans effet (type x0) : 0

} // namespace pe::CombatRules
