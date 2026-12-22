#include "pe/TypeHelper.hpp"

#include "pe/Resources.hpp"
#include "pe/StageCommon.hpp"
#include "pe/components/MoveComponents.hpp"

#include <nlohmann/json.hpp>

#include <stdexcept>

namespace pe::TypeHelper {

namespace {

// Meme ordre que PokemonType.
constexpr std::array<const char*, kTypeCount> kIds = {
    "normal", "fighting", "flying", "poison", "ground", "rock", "bug", "ghost", "steel",
    "fire", "water", "grass", "electric", "psychic", "ice", "dragon", "dark", "fairy"};

std::size_t index(PokemonType type)
{
    return static_cast<std::size_t>(type);
}

} // namespace

PokemonType fromId(const std::string& id)
{
    for (std::size_t i = 0; i < kTypeCount; ++i) {
        if (id == kIds[i]) {
            return static_cast<PokemonType>(i);
        }
    }
    throw std::runtime_error("type inconnu : '" + id + "'");
}

const char* id(PokemonType type)
{
    return kIds[index(type)];
}

TypeChart loadChart(const std::filesystem::path& path)
{
    const nlohmann::json json = StageCommon::readJson(path);
    TypeChart chart;
    for (auto& row : chart.multiplier) {
        row.fill(1.f);
    }
    try {
        for (const auto& [key, data] : json.items()) {
            fromId(key); // un type en trop est une faute de frappe
        }
        for (std::size_t defender = 0; defender < kTypeCount; ++defender) {
            const auto& data = json.at(kIds[defender]);
            chart.names[defender] = data.at("name").get<std::string>();
            const auto fill = [&](const char* list, float value) {
                for (const auto& attack : data.at(list)) {
                    chart.multiplier[index(fromId(attack.get<std::string>()))][defender] = value;
                }
            };
            fill("weaknesses", 2.f);
            fill("resistances", 0.5f);
            fill("immunities", 0.f);
        }
    } catch (const std::exception& e) {
        throw std::runtime_error(path.string() + " : " + e.what());
    }
    return chart;
}

void loadIcons(entt::registry& registry)
{
    const std::filesystem::path ui = "res/ui";
    TypeIcons icons;
    for (std::size_t i = 0; i < kTypeCount; ++i) {
        icons.types[i] = Resources::loadTexture(registry, ui / "types" / (std::string(kIds[i]) + ".png"));
    }
    icons.physical = Resources::loadTexture(registry, ui / "categories" / "physical.png");
    icons.special = Resources::loadTexture(registry, ui / "categories" / "special.png");
    registry.ctx().emplace<TypeIcons>(icons);
}

float effectiveness(entt::registry& registry, entt::entity move, entt::entity defender)
{
    const auto& row = registry.ctx().get<TypeChart>().multiplier[index(registry.get<MoveInfo>(move).type)];
    const auto& types = registry.get<PokemonTypes>(defender);
    float result = 1.f;
    for (int i = 0; i < types.count; ++i) {
        result *= row[index(types.types[i])];
    }
    return result;
}

bool sameType(entt::registry& registry, entt::entity pokemon, entt::entity move)
{
    const PokemonType type = registry.get<MoveInfo>(move).type;
    const auto& types = registry.get<PokemonTypes>(pokemon);
    for (int i = 0; i < types.count; ++i) {
        if (types.types[i] == type) {
            return true;
        }
    }
    return false;
}

} // namespace pe::TypeHelper
