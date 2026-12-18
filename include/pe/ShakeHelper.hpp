#pragma once

#include <SFML/System/Vector2.hpp>
#include <entt/entity/registry.hpp>

// Tremblement de la carte (ScreenShake en ctx), commun aux deux types de stage, comme FadeHelper.
// Tout ce qui est dessine avec la camera tremble (fond, pokemon, decors de carte) :
// CameraHelper::view ajoute offset(). Les decors d'ecran, l'interface et le curseur restent fixes.
namespace pe::ShakeHelper {

// Tremblement de `seconds` secondes, d'amplitude `strength` pixels d'ecran (diminue jusqu'a 0).
void start(entt::registry& registry, float seconds, float strength);
void update(entt::registry& registry, float dt);
bool isShaking(entt::registry& registry);
void reset(entt::registry& registry); // plus de tremblement

// Decalage actuel, en pixels d'ecran ({0, 0} sans tremblement). Pseudo-aleatoire mais reproductible.
sf::Vector2f offset(entt::registry& registry);

} // namespace pe::ShakeHelper
