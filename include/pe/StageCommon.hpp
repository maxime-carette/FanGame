#pragma once

#include <entt/entity/registry.hpp>
#include <nlohmann/json.hpp>

#include <filesystem>
#include <string>

// Outils de chargement communs aux deux types de stage.
namespace pe::StageCommon {

// Lit un fichier JSON (erreur claire si absent ou invalide).
nlohmann::json readJson(const std::filesystem::path& path);

std::string cellName(int x, int y);

// Case (x, y) du JSON : dans la carte et franchissable, sinon erreur. `what` sert au message.
entt::entity walkableTile(entt::registry& registry, const nlohmann::json& j, const std::string& what);

// Pose le pokemon sur la case (erreur si elle est deja occupee).
void placePokemon(entt::registry& registry, entt::entity pokemon, entt::entity tile, const std::string& what);

} // namespace pe::StageCommon
