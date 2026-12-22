#include "pe/PokemonFactory.hpp"

#include "pe/AnimationHelper.hpp"
#include "pe/Database.hpp"
#include "pe/PortraitHelper.hpp"
#include "pe/Resources.hpp"
#include "pe/components/MoveComponents.hpp"
#include "pe/components/PokemonComponents.hpp"
#include "pe/components/StageComponents.hpp"


#include <cstdio>
#include <stdexcept>
#include <string>

namespace pe::PokemonFactory {

namespace {

std::filesystem::path spriteDir(int id)
{
    char folder[8];
    std::snprintf(folder, sizeof(folder), "%04d", id);
    return std::filesystem::path("res") / "pokemon" / folder / "sprite";
}

} // namespace

int hpAtLevel(int base, int level) { return 2 * base * level / 100 + level + 10; }
int statAtLevel(int base, int level) { return 2 * base * level / 100 + 5; }

entt::entity createPokemon(entt::registry& registry, int id, int level)
{
    const auto& db = registry.ctx().get<GameDatabase>();
    const auto it = db.species.find(id);
    if (it == db.species.end()) {
        throw std::runtime_error("Pokemon inconnu dans pokemon.json : " + std::to_string(id));
    }
    const SpeciesData& species = it->second;

    const auto entity = registry.create();
    registry.emplace<PokemonInfo>(entity, id, species.name, level, 0, species.movePoints, entt::null);

    registry.emplace<PokemonTypes>(entity, species.types);

    PokemonStats stats;
    stats.maxHp = hpAtLevel(species.base.hp, level);
    stats.hp = stats.maxHp;
    stats.attack = statAtLevel(species.base.atk, level);
    stats.spAttack = statAtLevel(species.base.spAtk, level);
    stats.defense = statAtLevel(species.base.def, level);
    stats.spDefense = statAtLevel(species.base.spDef, level);
    stats.speed = statAtLevel(species.base.speed, level);
    registry.emplace<PokemonStats>(entity, stats);

    // Animations : catalogue partage par l'espece, Idle face au bas.
    Animator animator;
    animator.catalog = AnimationHelper::catalogFor(registry, id);
    registry.emplace<Animator>(entity, animator);
    registry.emplace<PokemonPortrait>(entity, PortraitHelper::load(registry, spriteDir(id).parent_path()));

    PokemonMovePool pool;
    for (const auto& moveId : species.moves) {
        const MoveData& data = db.moves.at(moveId);
        const auto move = registry.create();
        registry.emplace<MoveInfo>(move, data.name, data.pp, data.pp, data.power, data.category,
                                   data.accuracy, data.rangeMin, data.rangeMax, data.type);
        pool.moves[pool.count++] = move;
    }
    registry.emplace<PokemonMovePool>(entity, pool);

    return entity;
}

void markStageEntity(entt::registry& registry, entt::entity pokemon)
{
    registry.emplace_or_replace<StageEntity>(pokemon);
    const auto& pool = registry.get<PokemonMovePool>(pokemon);
    for (int i = 0; i < pool.count; ++i) {
        registry.emplace_or_replace<StageEntity>(pool.moves[i]);
    }
}

} // namespace pe::PokemonFactory
