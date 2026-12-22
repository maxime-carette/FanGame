#include "pe/ai/AiHelper.hpp"

#include "pe/ActionStateHelper.hpp"
#include "pe/RangeHelper.hpp"
#include "pe/TypeHelper.hpp"
#include "pe/components/ActionComponents.hpp"
#include "pe/components/MapComponents.hpp"
#include "pe/components/MoveComponents.hpp"
#include "pe/components/PokemonComponents.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <queue>

namespace pe::AiHelper {

namespace {

const MapInfo* findMap(entt::registry& registry)
{
    auto view = registry.view<MapInfo>();
    return view.empty() ? nullptr : &view.get<MapInfo>(view.front());
}

int cellIndex(entt::registry& registry, const MapInfo& map, entt::entity tile)
{
    const sf::Vector2i pos = registry.get<TileInfo>(tile).pos;
    return pos.y * map.width + pos.x;
}

bool onMap(entt::registry& registry, entt::entity pokemon)
{
    return registry.valid(pokemon) && registry.get<PokemonInfo>(pokemon).tile != entt::null;
}

// Pose `unit` sur `tile` le temps d'un calcul, puis le remet sur sa case (fin du bloc).
class PlacedOn {
public:
    PlacedOn(entt::registry& registry, entt::entity unit, entt::entity tile)
        : info_(registry.get<PokemonInfo>(unit)), previous_(info_.tile)
    {
        info_.tile = tile;
    }
    ~PlacedOn() { info_.tile = previous_; }
    PlacedOn(const PlacedOn&) = delete;
    PlacedOn& operator=(const PlacedOn&) = delete;

private:
    PokemonInfo& info_;
    entt::entity previous_;
};

entt::entity moveAt(entt::registry& registry, entt::entity unit, int index)
{
    const auto& pool = registry.get<PokemonMovePool>(unit);
    return index >= 0 && index < pool.count ? pool.moves[index] : entt::null;
}

constexpr std::array<sf::Vector2i, 4> kDirections{{{0, -1}, {1, 0}, {0, 1}, {-1, 0}}};

} // namespace

std::vector<entt::entity> enemiesOnMap(entt::registry& registry)
{
    std::vector<entt::entity> result;
    for (auto [entity, info] : registry.view<PokemonInfo>(entt::exclude<Playable>).each()) {
        if (info.tile != entt::null) {
            result.push_back(entity);
        }
    }
    // Ordre de creation (celui de map.json), pour un jeu reproductible.
    std::sort(result.begin(), result.end());
    return result;
}

std::vector<entt::entity> unitsToAct(entt::registry& registry)
{
    std::vector<entt::entity> result;
    for (const entt::entity enemy : enemiesOnMap(registry)) {
        if (ActionStateHelper::canEnd(registry, enemy)) {
            result.push_back(enemy);
        }
    }
    return result;
}

std::vector<entt::entity> opponents(entt::registry& registry, entt::entity unit)
{
    const bool unitIsAlly = registry.all_of<Playable>(unit);
    std::vector<entt::entity> result;
    for (auto [entity, info] : registry.view<PokemonInfo>().each()) {
        if (info.tile != entt::null && registry.all_of<Playable>(entity) != unitIsAlly) {
            result.push_back(entity);
        }
    }
    std::sort(result.begin(), result.end());
    return result;
}

std::vector<AiCandidate> candidates(entt::registry& registry, entt::entity unit)
{
    std::vector<AiCandidate> result;
    if (!onMap(registry, unit)) {
        return result;
    }
    const auto targets = opponents(registry, unit);
    const auto& pool = registry.get<PokemonMovePool>(unit);
    const bool canAttack = ActionStateHelper::stateOf(registry, unit) != ActionState::End;

    for (const auto& [tile, walk] : RangeHelper::moveCosts(registry, unit)) {
        result.push_back({unit, tile, entt::null, -1, walk}); // y aller sans attaquer
        if (!canAttack) {
            continue;
        }
        const sf::Vector2i from = registry.get<TileInfo>(tile).pos;
        for (int i = 0; i < pool.count; ++i) {
            const auto& move = registry.get<MoveInfo>(pool.moves[i]);
            if (move.pp <= 0) {
                continue;
            }
            for (const entt::entity target : targets) {
                if (TypeHelper::effectiveness(registry, pool.moves[i], target) == 0.f) {
                    continue; // sans effet : ce n'est pas une attaque
                }
                const sf::Vector2i to = registry.get<TileInfo>(registry.get<PokemonInfo>(target).tile).pos;
                const int d = RangeHelper::distance(from, to);
                if (d >= move.rangeMin && d <= move.rangeMax) {
                    result.push_back({unit, tile, target, i, walk});
                }
            }
        }
    }
    return result;
}

AttackHelper::Forecast forecastFrom(entt::registry& registry, entt::entity unit, entt::entity tile, int moveIndex,
                                    entt::entity target)
{
    const PlacedOn placed(registry, unit, tile);
    return AttackHelper::forecast(registry, unit, moveAt(registry, unit, moveIndex), target);
}

Threats threatsAgainst(entt::registry& registry, entt::entity unit)
{
    Threats threats;
    const MapInfo* map = findMap(registry);
    if (!map) {
        return threats;
    }
    threats.width = map->width;
    const size_t cells = static_cast<size_t>(map->width) * map->height;
    for (const entt::entity opponent : opponents(registry, unit)) {
        const entt::entity move = AttackHelper::equippedMove(registry, opponent);
        if (move == entt::null || registry.get<MoveInfo>(move).pp <= 0) {
            continue;
        }
        const auto& info = registry.get<MoveInfo>(move);
        Threats::Entry entry{opponent, std::vector<bool>(cells, false)};
        for (const entt::entity from : RangeHelper::reachableTiles(registry, opponent)) {
            const sf::Vector2i origin = registry.get<TileInfo>(from).pos;
            for (int dy = -info.rangeMax; dy <= info.rangeMax; ++dy) {
                for (int dx = -info.rangeMax; dx <= info.rangeMax; ++dx) {
                    const int d = std::abs(dx) + std::abs(dy);
                    const sf::Vector2i cell{origin.x + dx, origin.y + dy};
                    if (d < info.rangeMin || d > info.rangeMax || cell.x < 0 || cell.y < 0 || cell.x >= map->width ||
                        cell.y >= map->height) {
                        continue;
                    }
                    entry.canHit[static_cast<size_t>(cell.y * map->width + cell.x)] = true;
                }
            }
        }
        threats.entries.push_back(std::move(entry));
    }
    return threats;
}

float dangerOn(entt::registry& registry, const Threats& threats, entt::entity unit, entt::entity tile)
{
    if (tile == entt::null || threats.width == 0) {
        return 0.f;
    }
    const sf::Vector2i pos = registry.get<TileInfo>(tile).pos;
    const size_t index = static_cast<size_t>(pos.y * threats.width + pos.x);
    const PlacedOn placed(registry, unit, tile); // la defense depend de la case (bonus Defense)
    float total = 0.f;
    for (const auto& entry : threats.entries) {
        if (!entry.canHit[index]) {
            continue;
        }
        const entt::entity move = AttackHelper::equippedMove(registry, entry.opponent);
        const float hit = static_cast<float>(AttackHelper::hitChance(registry, entry.opponent, move, unit)) / 100.f;
        total += static_cast<float>(AttackHelper::damage(registry, entry.opponent, move, unit)) * hit;
    }
    return total;
}

float dangerOn(entt::registry& registry, entt::entity unit, entt::entity tile)
{
    return dangerOn(registry, threatsAgainst(registry, unit), unit, tile);
}

std::vector<int> opponentDistanceField(entt::registry& registry, entt::entity unit)
{
    const MapInfo* map = findMap(registry);
    if (!map) {
        return {};
    }
    std::vector<int> field(static_cast<size_t>(map->width) * map->height, -1);
    std::queue<sf::Vector2i> frontier;
    for (const entt::entity opponent : opponents(registry, unit)) {
        const sf::Vector2i pos = registry.get<TileInfo>(registry.get<PokemonInfo>(opponent).tile).pos;
        field[static_cast<size_t>(pos.y * map->width + pos.x)] = 0;
        frontier.push(pos);
    }
    // Parcours en largeur depuis tous les adversaires a la fois ; murs et eau bloquent.
    while (!frontier.empty()) {
        const sf::Vector2i current = frontier.front();
        frontier.pop();
        const int cost = field[static_cast<size_t>(current.y * map->width + current.x)];
        for (const auto& dir : kDirections) {
            const sf::Vector2i next = current + dir;
            const entt::entity tile = RangeHelper::tileAt(registry, next);
            if (tile == entt::null || isBlocked(registry.get<TileInfo>(tile).modifier)) {
                continue;
            }
            auto& value = field[static_cast<size_t>(next.y * map->width + next.x)];
            if (value == -1) {
                value = cost + 1;
                frontier.push(next);
            }
        }
    }
    return field;
}

int fieldAt(entt::registry& registry, const std::vector<int>& field, entt::entity tile)
{
    const MapInfo* map = findMap(registry);
    if (!map || tile == entt::null || field.empty()) {
        return -1;
    }
    return field[static_cast<size_t>(cellIndex(registry, *map, tile))];
}

int distanceToNearestOpponent(entt::registry& registry, entt::entity unit, entt::entity tile)
{
    return fieldAt(registry, opponentDistanceField(registry, unit), tile);
}

} // namespace pe::AiHelper
