#include "pe/RangeHelper.hpp"

#include "pe/AttackHelper.hpp"
#include "pe/components/ActionComponents.hpp"
#include "pe/components/MapComponents.hpp"
#include "pe/components/MoveComponents.hpp"
#include "pe/components/PokemonComponents.hpp"

#include <array>
#include <cstdlib>
#include <queue>
#include <unordered_map>

namespace pe::RangeHelper {

namespace {

const MapInfo* findMap(entt::registry& registry)
{
    auto view = registry.view<MapInfo>();
    return view.empty() ? nullptr : &view.get<MapInfo>(view.front());
}

// tuile -> pokemon qui l'occupe
std::unordered_map<entt::entity, entt::entity> occupancy(entt::registry& registry)
{
    std::unordered_map<entt::entity, entt::entity> result;
    for (auto [entity, info] : registry.view<PokemonInfo>().each()) {
        if (info.tile != entt::null) {
            result.emplace(info.tile, entity);
        }
    }
    return result;
}

entt::entity occupantOf(const std::unordered_map<entt::entity, entt::entity>& occ, entt::entity tile)
{
    const auto it = occ.find(tile);
    return it == occ.end() ? entt::null : it->second;
}

bool sameSide(entt::registry& registry, entt::entity a, entt::entity b)
{
    return registry.all_of<Playable>(a) == registry.all_of<Playable>(b);
}

constexpr std::array<sf::Vector2i, 4> kDirections{{{0, -1}, {1, 0}, {0, 1}, {-1, 0}}};

} // namespace

entt::entity tileAt(entt::registry& registry, sf::Vector2i cell)
{
    const MapInfo* map = findMap(registry);
    if (!map || cell.x < 0 || cell.y < 0 || cell.x >= map->width || cell.y >= map->height) {
        return entt::null;
    }
    return map->tiles[cell.y * map->width + cell.x];
}

int distance(sf::Vector2i a, sf::Vector2i b)
{
    return std::abs(a.x - b.x) + std::abs(a.y - b.y);
}

std::vector<entt::entity> reachableTiles(entt::registry& registry, entt::entity pokemon)
{
    const MapInfo* map = findMap(registry);
    if (!map || !registry.valid(pokemon) || !registry.all_of<PokemonInfo>(pokemon)) {
        return {};
    }
    const auto& info = registry.get<PokemonInfo>(pokemon);
    if (info.tile == entt::null) {
        return {};
    }

    const auto occ = occupancy(registry);
    std::vector<int> cost(static_cast<size_t>(map->width) * map->height, -1);
    std::vector<entt::entity> result{info.tile};
    std::queue<sf::Vector2i> frontier;

    const sf::Vector2i start = registry.get<TileInfo>(info.tile).pos;
    cost[start.y * map->width + start.x] = 0;
    frontier.push(start);

    // Parcours en largeur : chaque "vague" coute 1 point de mouvement de plus.
    while (!frontier.empty()) {
        const sf::Vector2i current = frontier.front();
        frontier.pop();
        const int currentCost = cost[current.y * map->width + current.x];
        if (currentCost >= info.movePoints) {
            continue;
        }

        for (const auto& dir : kDirections) {
            const sf::Vector2i next = current + dir;
            const entt::entity tile = tileAt(registry, next);
            if (tile == entt::null) {
                continue;
            }
            const int index = next.y * map->width + next.x;
            if (cost[index] != -1) {
                continue;
            }
            if (isBlocked(registry.get<TileInfo>(tile).modifier)) {
                continue;
            }
            const entt::entity occupant = occupantOf(occ, tile);
            if (occupant != entt::null && !sameSide(registry, pokemon, occupant)) {
                continue; // un ennemi bloque le passage
            }

            cost[index] = currentCost + 1;
            frontier.push(next);
            if (occupant == entt::null) {
                result.push_back(tile); // un allie se traverse mais on ne s'y arrete pas
            }
        }
    }
    return result;
}

std::vector<entt::entity> attackTiles(entt::registry& registry, entt::entity pokemon,
                                      const std::vector<entt::entity>& from, entt::entity move)
{
    const MapInfo* map = findMap(registry);
    if (!map || move == entt::null || !registry.all_of<MoveInfo>(move)) {
        return {};
    }

    struct Range { int min, max; };
    const auto& moveInfo = registry.get<MoveInfo>(move);
    const std::vector<Range> ranges{{moveInfo.rangeMin, moveInfo.rangeMax}};

    const auto occ = occupancy(registry);
    std::vector<char> excluded(static_cast<size_t>(map->width) * map->height, 0);
    for (const auto tile : from) {
        const auto pos = registry.get<TileInfo>(tile).pos;
        excluded[pos.y * map->width + pos.x] = 1;
    }

    std::vector<entt::entity> result;
    for (const auto origin : from) {
        const sf::Vector2i o = registry.get<TileInfo>(origin).pos;
        for (const auto& range : ranges) {
            for (int dy = -range.max; dy <= range.max; ++dy) {
                for (int dx = -range.max; dx <= range.max; ++dx) {
                    const int d = std::abs(dx) + std::abs(dy);
                    if (d < range.min || d > range.max) {
                        continue;
                    }
                    const sf::Vector2i cell{o.x + dx, o.y + dy};
                    const entt::entity tile = tileAt(registry, cell);
                    if (tile == entt::null) {
                        continue;
                    }
                    const int index = cell.y * map->width + cell.x;
                    if (excluded[index]) {
                        continue;
                    }
                    if (isBlocked(registry.get<TileInfo>(tile).modifier)) {
                        continue;
                    }
                    const entt::entity occupant = occupantOf(occ, tile);
                    if (occupant != entt::null && sameSide(registry, pokemon, occupant)) {
                        continue; // on n'attaque pas un allie
                    }
                    excluded[index] = 1;
                    result.push_back(tile);
                }
            }
        }
    }
    return result;
}

void clearRanges(entt::registry& registry)
{
    registry.clear<TileRange>();
}

void showRanges(entt::registry& registry, entt::entity pokemon)
{
    clearRanges(registry);
    if (!registry.valid(pokemon) || !registry.all_of<PokemonInfo>(pokemon)) {
        return;
    }

    // Sans machine (ex. un ennemi) : comme Idle.
    const auto* machine = registry.try_get<ActionStateMachine>(pokemon);
    const ActionState state = machine ? machine->state : ActionState::Idle;
    const entt::entity move = AttackHelper::equippedMove(registry, pokemon);

    switch (state) {
    case ActionState::Idle: {
        // Bleu : ou il peut aller ; rouge : ce qu'il peut toucher depuis ces cases.
        const auto moveTiles = reachableTiles(registry, pokemon);
        for (const auto tile : moveTiles) {
            registry.emplace<TileRange>(tile, TileRange::Kind::Move);
        }
        for (const auto tile : attackTiles(registry, pokemon, moveTiles, move)) {
            registry.emplace<TileRange>(tile, TileRange::Kind::Attack);
        }
        break;
    }
    case ActionState::Moved: {
        // Deja deplace : seulement ce qu'il peut toucher depuis sa case actuelle.
        const entt::entity here = registry.get<PokemonInfo>(pokemon).tile;
        if (here == entt::null) {
            break;
        }
        for (const auto tile : attackTiles(registry, pokemon, {here}, move)) {
            registry.emplace<TileRange>(tile, TileRange::Kind::Attack);
        }
        break;
    }
    case ActionState::End:
        break;
    }
}

} // namespace pe::RangeHelper
