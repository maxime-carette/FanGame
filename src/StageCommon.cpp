#include "pe/StageCommon.hpp"

#include "pe/CursorHelper.hpp"
#include "pe/RangeHelper.hpp"
#include "pe/components/MapComponents.hpp"
#include "pe/components/PokemonComponents.hpp"

#include <fstream>
#include <stdexcept>

namespace pe::StageCommon {

nlohmann::json readJson(const std::filesystem::path& path)
{
    std::ifstream file(path);
    if (!file) {
        throw std::runtime_error("Fichier introuvable : " + path.string());
    }
    try {
        return nlohmann::json::parse(file);
    } catch (const nlohmann::json::exception& e) {
        throw std::runtime_error("JSON invalide dans " + path.string() + " : " + e.what());
    }
}

std::string cellName(int x, int y)
{
    return "(" + std::to_string(x) + ", " + std::to_string(y) + ")";
}

entt::entity walkableTile(entt::registry& registry, const nlohmann::json& j, const std::string& what)
{
    const int x = j.at("x").get<int>();
    const int y = j.at("y").get<int>();
    const entt::entity tile = RangeHelper::tileAt(registry, {x, y});
    if (tile == entt::null) {
        throw std::runtime_error(what + " hors de la carte en " + cellName(x, y));
    }
    if (isBlocked(registry.get<TileInfo>(tile).modifier)) {
        throw std::runtime_error(what + " sur un mur ou de l'eau en " + cellName(x, y));
    }
    return tile;
}

void placePokemon(entt::registry& registry, entt::entity pokemon, entt::entity tile, const std::string& what)
{
    if (CursorHelper::pokemonOnTile(registry, tile) != entt::null) {
        const auto pos = registry.get<TileInfo>(tile).pos;
        throw std::runtime_error(what + " sur une case deja occupee " + cellName(pos.x, pos.y));
    }
    registry.get<PokemonInfo>(pokemon).tile = tile;
}

} // namespace pe::StageCommon
