#pragma once

#include "pe/components/AnimationComponents.hpp"

#include <entt/entity/registry.hpp>

namespace pe::AnimationHelper {

// Catalogue de l'espece (AnimationLibrary en ctx), charge depuis AnimData.xml la premiere fois.
// nullptr si l'espece n'a aucun fichier d'animation.
const AnimationCatalog* catalogFor(entt::registry& registry, int pokemonId);

bool has(entt::registry& registry, entt::entity pokemon, AnimId anim);

// Joue une animation depuis sa premiere image. Absente -> Idle.
// AnimWait::Yes : le joueur est bloque (InputLock) jusqu'a la fin de l'animation ;
// ignore pour une animation qui boucle (elle ne finit jamais).
void play(entt::registry& registry, entt::entity pokemon, AnimId anim, AnimWait wait = AnimWait::No);

// Image courante a dessiner (nullptr si pas de catalogue) : clip + rectangle dans la planche.
const AnimationClip* currentClip(entt::registry& registry, entt::entity pokemon);
sf::IntRect currentFrameRect(entt::registry& registry, entt::entity pokemon);

// Fait avancer les images de tous les Animator et termine les chutes (Fainting).
void update(entt::registry& registry, float dt);

} // namespace pe::AnimationHelper
