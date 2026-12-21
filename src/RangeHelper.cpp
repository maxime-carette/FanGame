#include "pe/RangeHelper.hpp"

#include "pe/AttackHelper.hpp"
#include "pe/CursorHelper.hpp"
#include "pe/InputLock.hpp"
#include "pe/components/ActionComponents.hpp"
#include "pe/components/StageComponents.hpp"
#include "pe/components/MapComponents.hpp"
#include "pe/components/MoveComponents.hpp"
#include "pe/components/PokemonComponents.hpp"

#include <algorithm>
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

namespace {

// Resultat du parcours en largeur depuis la case d'un pokemon.
struct Search {
    std::vector<entt::entity> stoppable; // cases ou il peut s'arreter (depart inclus), dans l'ordre de visite
    std::vector<int> parent;             // index de la case d'ou l'on vient (-1 = depart ou non visitee)
    std::vector<int> cost;               // points de mouvement depenses (-1 = non visitee)
    int width = 0;
};

// Parcours en largeur : chaque "vague" coute 1 point de mouvement de plus.
// Murs/eau et ennemis bloquent ; un allie se traverse mais on ne s'y arrete pas.
Search search(entt::registry& registry, entt::entity pokemon)
{
    Search s;
    const MapInfo* map = findMap(registry);
    if (!map || !registry.valid(pokemon) || !registry.all_of<PokemonInfo>(pokemon)) {
        return s;
    }
    const auto& info = registry.get<PokemonInfo>(pokemon);
    if (info.tile == entt::null) {
        return s;
    }

    const auto occ = occupancy(registry);
    const size_t cells = static_cast<size_t>(map->width) * map->height;
    s.width = map->width;
    s.cost.assign(cells, -1);
    s.parent.assign(cells, -1);
    s.stoppable.push_back(info.tile);
    std::queue<sf::Vector2i> frontier;

    const sf::Vector2i start = registry.get<TileInfo>(info.tile).pos;
    s.cost[start.y * map->width + start.x] = 0;
    frontier.push(start);

    while (!frontier.empty()) {
        const sf::Vector2i current = frontier.front();
        frontier.pop();
        const int currentIndex = current.y * map->width + current.x;
        const int currentCost = s.cost[currentIndex];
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
            if (s.cost[index] != -1) {
                continue;
            }
            if (isBlocked(registry.get<TileInfo>(tile).modifier)) {
                continue;
            }
            const entt::entity occupant = occupantOf(occ, tile);
            if (occupant != entt::null && !sameSide(registry, pokemon, occupant)) {
                continue; // un ennemi bloque le passage
            }

            s.cost[index] = currentCost + 1;
            s.parent[index] = currentIndex;
            frontier.push(next);
            if (occupant == entt::null) {
                s.stoppable.push_back(tile); // un allie se traverse mais on ne s'y arrete pas
            }
        }
    }
    return s;
}

} // namespace

std::vector<entt::entity> reachableTiles(entt::registry& registry, entt::entity pokemon)
{
    return search(registry, pokemon).stoppable;
}

std::vector<std::pair<entt::entity, int>> moveCosts(entt::registry& registry, entt::entity pokemon)
{
    const Search s = search(registry, pokemon);
    std::vector<std::pair<entt::entity, int>> result;
    result.reserve(s.stoppable.size());
    for (const entt::entity tile : s.stoppable) {
        const sf::Vector2i pos = registry.get<TileInfo>(tile).pos;
        result.emplace_back(tile, s.cost[pos.y * s.width + pos.x]);
    }
    return result;
}

std::vector<entt::entity> pathTo(entt::registry& registry, entt::entity pokemon, entt::entity tile)
{
    const Search s = search(registry, pokemon);
    if (tile == entt::null || s.stoppable.empty()) {
        return {};
    }
    // La case doit etre une case ou il peut s'arreter (et pas sa propre case).
    if (tile == s.stoppable.front() ||
        std::find(s.stoppable.begin(), s.stoppable.end(), tile) == s.stoppable.end()) {
        return {};
    }
    const MapInfo* map = findMap(registry);
    std::vector<entt::entity> path;
    const sf::Vector2i end = registry.get<TileInfo>(tile).pos;
    // On remonte depuis l'arrivee jusqu'au depart (exclu).
    for (int index = end.y * s.width + end.x; s.parent[index] != -1; index = s.parent[index]) {
        path.push_back(map->tiles[index]);
    }
    std::reverse(path.begin(), path.end());
    return path;
}

std::vector<entt::entity> pathBetween(entt::registry& registry, entt::entity from, entt::entity to)
{
    const MapInfo* map = findMap(registry);
    if (!map || from == entt::null || to == entt::null || from == to) {
        return {};
    }
    const sf::Vector2i start = registry.get<TileInfo>(from).pos;
    const sf::Vector2i end = registry.get<TileInfo>(to).pos;
    std::vector<int> parent(static_cast<size_t>(map->width) * map->height, -2); // -2 = non visitee
    const int startIndex = start.y * map->width + start.x;
    const int endIndex = end.y * map->width + end.x;
    parent[startIndex] = -1;
    std::queue<sf::Vector2i> frontier;
    frontier.push(start);

    // Parcours en largeur sans limite ; seuls les murs et l'eau bloquent.
    while (!frontier.empty() && parent[endIndex] == -2) {
        const sf::Vector2i current = frontier.front();
        frontier.pop();
        for (const auto& dir : kDirections) {
            const sf::Vector2i next = current + dir;
            const entt::entity tile = tileAt(registry, next);
            if (tile == entt::null) {
                continue;
            }
            const int index = next.y * map->width + next.x;
            if (parent[index] != -2 || isBlocked(registry.get<TileInfo>(tile).modifier)) {
                continue;
            }
            parent[index] = current.y * map->width + current.x;
            frontier.push(next);
        }
    }
    if (parent[endIndex] == -2) {
        return {}; // inaccessible
    }
    std::vector<entt::entity> path;
    for (int index = endIndex; index != startIndex; index = parent[index]) {
        path.push_back(map->tiles[index]);
    }
    std::reverse(path.begin(), path.end());
    return path;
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

void clearHoverRanges(entt::registry& registry)
{
    registry.clear<TileHoverRange>();
    registry.ctx().insert_or_assign(HoverRange{});
}

entt::entity hoverShown(entt::registry& registry)
{
    const auto* hover = registry.ctx().find<HoverRange>();
    return hover ? hover->shown : entt::null;
}

void showHoverRanges(entt::registry& registry, entt::entity pokemon)
{
    clearHoverRanges(registry);
    if (!registry.valid(pokemon) || !registry.all_of<PokemonInfo>(pokemon)
        || registry.get<PokemonInfo>(pokemon).tile == entt::null) {
        return;
    }
    // Toujours comme en Idle : jusqu'ou il peut aller et frapper au prochain tour.
    const auto moveTiles = reachableTiles(registry, pokemon);
    for (const auto tile : moveTiles) {
        registry.emplace<TileHoverRange>(tile, TileRange::Kind::Move);
    }
    for (const auto tile : attackTiles(registry, pokemon, moveTiles, AttackHelper::equippedMove(registry, pokemon))) {
        registry.emplace<TileHoverRange>(tile, TileRange::Kind::Attack);
    }
    registry.ctx().get<HoverRange>().shown = pokemon;
}

void updateHover(entt::registry& registry)
{
    entt::entity wanted = CursorHelper::hoveredPokemon(registry);
    const auto* state = registry.ctx().find<StageState>();
    if (InputLock::isLocked(registry) || (state && state->phase != Phase::Player)
        || (wanted != entt::null && registry.all_of<Selected>(wanted))) {
        wanted = entt::null;
    }
    if (wanted == hoverShown(registry)) {
        return; // rien n'a change : on ne recalcule pas
    }
    if (wanted == entt::null) {
        clearHoverRanges(registry);
    } else {
        showHoverRanges(registry, wanted);
    }
}

} // namespace pe::RangeHelper
