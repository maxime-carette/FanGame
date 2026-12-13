#pragma once

#include "pe/components/PortraitComponents.hpp"

#include <entt/entity/registry.hpp>

#include <optional>
#include <string>

// Les repliques facon Donjon Mystere, communes aux deux types de stage.
// Une replique ouverte = une entite DialogueLine qui porte un verrou (InputLock) :
// clics de jeu, phases, conditions de fin et script de cinematique attendent qu'on la ferme.
namespace pe::DialogueHelper {

// Ouvre une replique (ferme la precedente s'il y en a une). speaker = entt::null pour un narrateur.
// Si `expression` est donnee, le portrait du speaker la prend.
void open(entt::registry& registry, entt::entity speaker, const std::string& utf8Text,
          std::optional<Expression> expression = std::nullopt);

bool isOpen(entt::registry& registry);

// L'entite de la replique ouverte (entt::null sinon).
entt::entity current(entt::registry& registry);

// Le texte est-il entierement affiche ?
bool isFullyRevealed(entt::registry& registry);

// Fait defiler le texte (DialogueRules::kCharsPerSecond).
void update(entt::registry& registry, float dt);

// Entree ou clic : texte pas fini -> tout afficher ; fini -> fermer.
void confirm(entt::registry& registry);

// Ferme la replique ouverte (detruit l'entite, ce qui retire son verrou).
void close(entt::registry& registry);

} // namespace pe::DialogueHelper
