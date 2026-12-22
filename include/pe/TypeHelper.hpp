#pragma once

#include "pe/components/TypeComponents.hpp"

#include <entt/entity/registry.hpp>

#include <filesystem>
#include <string>

namespace pe::TypeHelper {

// "fire" -> PokemonType::Fire. Lance std::runtime_error si le type n'existe pas.
PokemonType fromId(const std::string& id);

// PokemonType::Fire -> "fire" : la cle dans les JSON, et le nom de l'icone.
const char* id(PokemonType type);

// Lit types.json, ecrit du cote du defenseur : weaknesses x2, resistances x0.5, immunities x0.
// Lance std::runtime_error si un type manque ou n'existe pas.
TypeChart loadChart(const std::filesystem::path& path);

// Charge les icones dans registry.ctx(). Apres TextureCache.
void loadIcons(entt::registry& registry);

// Multiplicateur de l'attaque contre les 1 ou 2 types du defenseur : 0, 0.25, 0.5, 1, 2 ou 4.
float effectiveness(entt::registry& registry, entt::entity move, entt::entity defender);

// L'attaque est-elle d'un des types du pokemon ? (bonus CombatRules::kSameTypeBonus)
bool sameType(entt::registry& registry, entt::entity pokemon, entt::entity move);

} // namespace pe::TypeHelper
