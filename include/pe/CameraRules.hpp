#pragma once

#include <cstddef>

// Constantes de la camera, a ajuster ici (durees en secondes, longueurs en pixels d'ecran).
namespace pe::CameraRules {

inline constexpr float kCombatZoom = 2.5f;     // zoom au debut d'un combat

// Defilement par les bords
inline constexpr float kEdgeMargin = 20.f;     // bande pres du bord qui declenche le defilement
inline constexpr float kEdgeDelay = 0.15f;     // temps a y rester avant que ca defile (aller vers une fiche)
inline constexpr float kScrollSpeed = 800.f;   // par seconde, la meme a tous les zooms

// Mouvements automatiques
inline constexpr float kSelectSeconds = 0.25f; // selection, annulation : montrer l'allie et sa portee
inline constexpr float kEnemySeconds = 0.35f;  // aller sur l'ennemi qui joue, ou montrer sa cible
inline constexpr float kReturnSeconds = 0.5f;  // fin de la phase ennemie : retour a la vue du joueur
inline constexpr float kFollowSpeed = 8.f;     // suivi (cinematique) : plus grand = plus colle au pokemon

// Ouverture du combat
inline constexpr std::size_t kMaxOpeningStops = 3;
inline constexpr float kOpeningSeconds = 0.9f; // glissement entre deux arrets
inline constexpr float kOpeningHold = 0.8f;    // pause sur chaque arret

} // namespace pe::CameraRules
