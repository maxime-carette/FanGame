#pragma once

#include <entt/entity/registry.hpp>

namespace pe::PokemonFactory {

// Cree l'entite pokemon (PokemonInfo, PokemonTypes, PokemonStats, Animator, PokemonPortrait, PokemonMovePool)
// et une entite par attaque, depuis la GameDatabase en ctx.
entt::entity createPokemon(entt::registry& registry, int id, int level);

// Ajoute le tag StageEntity au pokemon et a ses attaques.
void markStageEntity(entt::registry& registry, entt::entity pokemon);

// Formules officielles simplifiees (sans IV/EV/nature).
int hpAtLevel(int base, int level);
int statAtLevel(int base, int level);

} // namespace pe::PokemonFactory
