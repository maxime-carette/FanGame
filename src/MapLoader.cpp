#include "pe/MapLoader.hpp"

#include "pe/components/StageComponents.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace pe::MapLoader {

namespace {

std::string trimEnd(std::string s)
{
    while (!s.empty() && (s.back() == '\r' || s.back() == ' ' || s.back() == '\t')) {
        s.pop_back();
    }
    return s;
}

} // namespace

Terrain readPmdmap(const std::filesystem::path& path)
{
    std::ifstream file(path);
    if (!file) {
        throw std::runtime_error("Terrain introuvable : " + path.string() +
                                 " (enregistre-le depuis MapMaker a cote du PNG)");
    }

    Terrain terrain;
    std::string line;
    bool hasSize = false;
    while (std::getline(file, line)) {
        line = trimEnd(line);
        if (line.rfind("size ", 0) == 0) {
            std::istringstream ss(line.substr(5));
            ss >> terrain.width >> terrain.height;
            if (!ss || terrain.width <= 0 || terrain.height <= 0) {
                throw std::runtime_error(path.string() + " : ligne 'size' invalide");
            }
            hasSize = true;
        } else if (line == "terrain") {
            if (!hasSize) {
                throw std::runtime_error(path.string() + " : 'terrain' avant 'size'");
            }
            terrain.cells.reserve(static_cast<size_t>(terrain.width) * terrain.height);
            for (int y = 0; y < terrain.height; ++y) {
                if (!std::getline(file, line)) {
                    throw std::runtime_error(path.string() + " : terrain incomplet");
                }
                line = trimEnd(line);
                if (static_cast<int>(line.size()) < terrain.width) {
                    throw std::runtime_error(path.string() + " : ligne " + std::to_string(y) +
                                             " du terrain trop courte");
                }
                for (int x = 0; x < terrain.width; ++x) {
                    switch (line[x]) {
                    case '.': terrain.cells.push_back(TileModifier::None); break;
                    case '~': terrain.cells.push_back(TileModifier::Water); break;
                    default:  terrain.cells.push_back(TileModifier::Wall); break; // '#' (comme MapMaker)
                    }
                }
            }
            return terrain; // tileset, seed et overrides sont purement visuels
        }
    }
    throw std::runtime_error(path.string() + " : section 'terrain' manquante");
}

entt::entity createMap(entt::registry& registry, const Terrain& terrain, int tileSize,
                       const std::filesystem::path& backgroundPath)
{
    const auto mapEntity = registry.create();
    MapInfo info;
    info.width = terrain.width;
    info.height = terrain.height;
    info.tileSize = tileSize;
    info.backgroundPath = backgroundPath;
    info.tiles.reserve(terrain.cells.size());

    for (int y = 0; y < terrain.height; ++y) {
        for (int x = 0; x < terrain.width; ++x) {
            const auto tile = registry.create();
            registry.emplace<TileInfo>(tile, sf::Vector2i{x, y}, terrain.cells[y * terrain.width + x]);
            registry.emplace<StageEntity>(tile);
            info.tiles.push_back(tile);
        }
    }

    registry.emplace<MapInfo>(mapEntity, std::move(info));
    registry.emplace<StageEntity>(mapEntity);
    return mapEntity;
}

} // namespace pe::MapLoader
