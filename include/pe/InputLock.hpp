#pragma once

#include <entt/entity/registry.hpp>

// Regle globale : tant qu'une entite porte BlocksInput, le joueur ne peut rien faire.
// Celui qui doit faire attendre (marche, chute au KO, animation bloquante, plus tard dialogue...)
// appelle acquire, puis release quand il a fini. Le compteur permet a une meme entite de
// bloquer pour plusieurs raisons a la fois sans que l'une libere le verrou de l'autre.
namespace pe::InputLock {

void acquire(entt::registry& registry, entt::entity entity);  // count++ (pose BlocksInput si besoin)
void release(entt::registry& registry, entt::entity entity);  // count-- ; BlocksInput retire a 0
bool isLocked(entt::registry& registry);                      // au moins une entite bloque

} // namespace pe::InputLock
