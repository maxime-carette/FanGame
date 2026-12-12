#pragma once

#include <entt/entity/registry.hpp>

// Regle globale : tant qu'une entite porte le tag BlocksInput, le joueur ne peut rien faire.
// Celui qui doit faire attendre (chute au KO, et plus tard dialogue, animation d'attaque...)
// pose le tag, puis le retire quand il a fini.
namespace pe::InputLock {

bool isLocked(entt::registry& registry);

} // namespace pe::InputLock
