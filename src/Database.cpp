#include "pe/Database.hpp"

#include "pe/TypeHelper.hpp"

#include <nlohmann/json.hpp>

#include <fstream>
#include <stdexcept>

namespace pe {

namespace {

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

// Un type, avec dans l'erreur qui le demande.
PokemonType readType(const nlohmann::json& id, const std::string& owner)
{
    try {
        return TypeHelper::fromId(id.get<std::string>());
    } catch (const std::runtime_error& e) {
        throw std::runtime_error(owner + " : " + e.what());
    }
}

} // namespace

GameDatabase loadDatabase(const std::filesystem::path& pokemonJson, const std::filesystem::path& movesJson)
{
    GameDatabase db;

    // Les JSON sont gardes dans des variables : boucler sur readJson(...).items() ferait
    // pointer la boucle vers un temporaire deja detruit.
    const nlohmann::json movesData = readJson(movesJson);
    const nlohmann::json pokemonData = readJson(pokemonJson);

    try {
        for (const auto& [key, m] : movesData.items()) {
            MoveData move;
            move.id = key;
            move.name = m.at("name").get<std::string>();
            move.type = readType(m.at("type"), "attaque '" + key + "'");
            const auto category = m.at("category").get<std::string>();
            if (category == "physical") {
                move.category = MoveCategory::Physical;
            } else if (category == "special") {
                move.category = MoveCategory::Special;
            } else {
                throw std::runtime_error("attaque '" + key + "' : categorie '" + category +
                                         "' inconnue (physical ou special)");
            }
            move.power = m.at("power").get<int>();
            move.accuracy = m.at("accuracy").get<int>();
            move.pp = m.at("pp").get<int>();
            move.rangeMin = m.at("rangeMin").get<int>();
            move.rangeMax = m.at("rangeMax").get<int>();
            if (move.rangeMin < 1 || move.rangeMax < move.rangeMin) {
                throw std::runtime_error("attaque '" + key + "' : portee invalide");
            }
            db.moves.emplace(key, std::move(move));
        }

        for (const auto& [key, p] : pokemonData.items()) {
            SpeciesData species;
            species.id = std::stoi(key);
            species.name = p.at("name").get<std::string>();
            const auto& types = p.at("types");
            if (!types.is_array() || types.empty() || types.size() > species.types.types.size()) {
                throw std::runtime_error("pokemon " + key + " : il faut 1 ou 2 types");
            }
            for (const auto& type : types) {
                species.types.types[species.types.count++] = readType(type, "pokemon " + key);
            }
            const auto& b = p.at("base");
            species.base = {b.at("hp").get<int>(),    b.at("atk").get<int>(),   b.at("def").get<int>(),
                            b.at("spAtk").get<int>(), b.at("spDef").get<int>(), b.at("speed").get<int>()};
            species.movePoints = p.at("movePoints").get<int>();
            species.moves = p.at("moves").get<std::vector<std::string>>();
            if (species.moves.empty() || species.moves.size() > 4) {
                throw std::runtime_error("pokemon " + key + " : il faut entre 1 et 4 attaques");
            }
            for (const auto& moveId : species.moves) {
                if (!db.moves.contains(moveId)) {
                    throw std::runtime_error("pokemon " + key + " : attaque inconnue '" + moveId + "'");
                }
            }
            db.species.emplace(species.id, std::move(species));
        }
    } catch (const nlohmann::json::exception& e) {
        throw std::runtime_error(std::string("Donnees invalides : ") + e.what());
    }

    return db;
}

} // namespace pe
