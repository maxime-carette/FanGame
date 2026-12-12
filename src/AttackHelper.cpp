#include "pe/AttackHelper.hpp"

#include "pe/AnimationHelper.hpp"
#include "pe/CombatRules.hpp"
#include "pe/PortraitHelper.hpp"
#include "pe/RangeHelper.hpp"
#include "pe/components/ActionComponents.hpp"
#include "pe/components/MapComponents.hpp"
#include "pe/components/MoveComponents.hpp"
#include "pe/components/PokemonComponents.hpp"
#include "pe/components/StageComponents.hpp"

#include <algorithm>
#include <random>
#include <tuple>
#include <vector>

namespace pe::AttackHelper {

namespace {

TileModifier tileModifierOf(entt::registry& registry, entt::entity pokemon)
{
    const entt::entity tile = registry.get<PokemonInfo>(pokemon).tile;
    return tile == entt::null ? TileModifier::None : registry.get<TileInfo>(tile).modifier;
}

bool roll(entt::registry& registry, int chance)
{
    std::uniform_int_distribution<int> percent(0, 99);
    return percent(registry.ctx().get<CombatRng>().engine) < chance;
}

// Applique un coup (PP -1, tirage, degats). Renvoie {touche, degats}.
std::pair<bool, int> strike(entt::registry& registry, entt::entity attacker, entt::entity move, entt::entity defender)
{
    auto& info = registry.get<MoveInfo>(move);
    info.pp = std::max(0, info.pp - 1);
    if (!roll(registry, hitChance(registry, attacker, move, defender))) {
        return {false, 0};
    }
    const int dmg = damage(registry, attacker, move, defender);
    auto& stats = registry.get<PokemonStats>(defender);
    stats.hp = std::max(0, stats.hp - dmg);
    PortraitHelper::updateFromHealth(registry, defender); // Pain sous un quart des PV
    return {true, dmg};
}

bool canCounter(entt::registry& registry, entt::entity defender, entt::entity attacker)
{
    const entt::entity counterMove = equippedMove(registry, defender);
    return counterMove != entt::null && registry.get<MoveInfo>(counterMove).pp > 0 &&
           inRange(registry, defender, counterMove, attacker);
}

} // namespace

entt::entity equippedMove(entt::registry& registry, entt::entity pokemon)
{
    const auto* pool = registry.try_get<PokemonMovePool>(pokemon);
    if (!pool || pool->count == 0 || pool->equipped < 0 || pool->equipped >= pool->count) {
        return entt::null;
    }
    return pool->moves[pool->equipped];
}

void ensureUsableEquipped(entt::registry& registry, entt::entity pokemon)
{
    auto* pool = registry.try_get<PokemonMovePool>(pokemon);
    if (!pool || pool->count == 0) {
        return;
    }
    if (registry.get<MoveInfo>(pool->moves[pool->equipped]).pp > 0) {
        return;
    }
    for (int i = 1; i < pool->count; ++i) {
        const int index = (pool->equipped + i) % pool->count;
        if (registry.get<MoveInfo>(pool->moves[index]).pp > 0) {
            pool->equipped = index;
            return;
        }
    }
}

bool inRange(entt::registry& registry, entt::entity attacker, entt::entity move, entt::entity defender)
{
    const entt::entity from = registry.get<PokemonInfo>(attacker).tile;
    const entt::entity to = registry.get<PokemonInfo>(defender).tile;
    if (from == entt::null || to == entt::null || move == entt::null) {
        return false;
    }
    const auto& info = registry.get<MoveInfo>(move);
    const int d = RangeHelper::distance(registry.get<TileInfo>(from).pos, registry.get<TileInfo>(to).pos);
    return d >= info.rangeMin && d <= info.rangeMax;
}

int damage(entt::registry& registry, entt::entity attacker, entt::entity move, entt::entity defender)
{
    const auto& info = registry.get<MoveInfo>(move);
    const auto& a = registry.get<PokemonStats>(attacker);
    const auto& d = registry.get<PokemonStats>(defender);
    const bool physical = info.category == MoveCategory::Physical;

    int attack = physical ? a.attack : a.spAttack;
    const TileModifier attackerTile = tileModifierOf(registry, attacker);
    if ((physical && attackerTile == TileModifier::Attack) || (!physical && attackerTile == TileModifier::SpAttack)) {
        attack += CombatRules::kTileBonus;
    }

    int defense = physical ? d.defense : d.spDefense;
    if (tileModifierOf(registry, defender) == TileModifier::Defense) {
        defense += CombatRules::kTileBonus;
    }

    return std::max(CombatRules::kMinDamage, attack + info.power / CombatRules::kPowerDivisor - defense);
}

int hitChance(entt::registry& registry, entt::entity /*attacker*/, entt::entity move, entt::entity /*defender*/)
{
    return std::clamp(registry.get<MoveInfo>(move).accuracy, 0, 100);
}

Forecast forecast(entt::registry& registry, entt::entity attacker, entt::entity move, entt::entity defender)
{
    Forecast f;
    f.damage = damage(registry, attacker, move, defender);
    f.hitChance = hitChance(registry, attacker, move, defender);
    f.defenderHpAfter = std::max(0, registry.get<PokemonStats>(defender).hp - f.damage);
    if (canCounter(registry, defender, attacker)) {
        f.counter = true;
        f.counterMove = equippedMove(registry, defender);
        f.counterDamage = damage(registry, defender, f.counterMove, attacker);
        f.counterHitChance = hitChance(registry, defender, f.counterMove, attacker);
    }
    return f;
}

AttackResult resolve(entt::registry& registry, entt::entity attacker, entt::entity move, entt::entity defender)
{
    AttackResult result;
    LastCombat last;
    last.valid = true;
    last.attacker = registry.get<PokemonInfo>(attacker).name;
    last.defender = registry.get<PokemonInfo>(defender).name;
    last.move = registry.get<MoveInfo>(move).name;

    // 1. L'attaque
    std::tie(result.hit, result.damage) = strike(registry, attacker, move, defender);
    result.defenderKo = registry.get<PokemonStats>(defender).hp <= 0;

    // 2. La riposte, avec l'attaque equipee du defenseur
    if (!result.defenderKo && canCounter(registry, defender, attacker)) {
        const entt::entity counterMove = equippedMove(registry, defender);
        last.counterMove = registry.get<MoveInfo>(counterMove).name;
        result.countered = true;
        std::tie(result.counterHit, result.counterDamage) = strike(registry, defender, counterMove, attacker);
        result.attackerKo = registry.get<PokemonStats>(attacker).hp <= 0;
        ensureUsableEquipped(registry, defender);
    }
    ensureUsableEquipped(registry, attacker);

    last.result = result;
    registry.ctx().get<LastCombat>() = last;

    // 3. KO (apres avoir lu tout ce dont on a besoin : un ennemi KO est detruit)
    if (result.defenderKo) {
        knockOut(registry, defender);
    }
    if (result.attackerKo) {
        knockOut(registry, attacker);
    }
    checkOutcome(registry);
    return result;
}

void knockOut(entt::registry& registry, entt::entity pokemon)
{
    registry.remove<Selected, Targeted, ActionStateMachine>(pokemon);
    auto& info = registry.get<PokemonInfo>(pokemon);
    const entt::entity tile = info.tile;

    // Regles (instantane) : il n'est plus sur la carte.
    info.tile = entt::null;
    if (registry.all_of<Playable>(pokemon)) {
        registry.emplace_or_replace<Fainted>(pokemon); // allie : reste dans le roster
    }

    // Affichage : s'il a une animation de chute, on la joue jusqu'au bout avant de le retirer,
    // et le joueur attend (BlocksInput). AnimationHelper::update termine la chute.
    if (tile != entt::null && AnimationHelper::has(registry, pokemon, AnimId::Faint)) {
        registry.emplace_or_replace<Fainting>(pokemon, tile);
        registry.emplace_or_replace<BlocksInput>(pokemon);
        AnimationHelper::play(registry, pokemon, AnimId::Faint);
        return;
    }
    if (registry.all_of<Playable>(pokemon)) {
        return;
    }
    // Ennemi sans animation de chute : detruit tout de suite avec ses attaques.
    const auto& pool = registry.get<PokemonMovePool>(pokemon);
    std::vector<entt::entity> moves(pool.moves.begin(), pool.moves.begin() + pool.count);
    registry.destroy(moves.begin(), moves.end());
    registry.destroy(pokemon);
}

void checkOutcome(entt::registry& registry)
{
    bool anyEnemy = false;
    bool anyAlly = false;
    for (auto [entity, info] : registry.view<PokemonInfo>().each()) {
        if (info.tile == entt::null) {
            continue;
        }
        if (registry.all_of<Playable>(entity)) {
            anyAlly = true;
        } else {
            anyEnemy = true;
        }
    }
    auto& state = registry.ctx().get<StageState>();
    if (!anyEnemy) {
        state.outcome = Outcome::Victory;
    } else if (!anyAlly) {
        state.outcome = Outcome::Defeat;
    }
}

} // namespace pe::AttackHelper
