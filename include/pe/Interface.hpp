#pragma once

#include "pe/ui/InterfaceHit.hpp"
#include "pe/ui/PokemonCombatInfo.hpp"
#include "pe/ui/PrevisionInfo.hpp"
#include "pe/ui/StageTitle.hpp"

#include <SFML/Graphics/Rect.hpp>
#include <SFML/System/Vector2.hpp>
#include <entt/entity/registry.hpp>

#include <optional>

// L'interface de combat : quels morceaux sont a l'ecran, et lequel est sous le curseur.
namespace pe::Interface {

// Ce qui est a l'ecran en ce moment. Recalcule a chaque image et a chaque clic : le dessin
// (Renderer::renderInterface) et le clic (hitTest) partent du meme objet, ils ne peuvent pas diverger.
struct CombatScreen {
    StageTitle title;                       // toujours
    std::optional<PokemonCombatInfo> ally;  // l'allie Selected, sinon l'allie survole
    std::optional<PokemonCombatInfo> enemy; // l'ennemi Targeted, sinon l'ennemi survole
    std::optional<PrevisionInfo> prevision; // allie selectionne + ennemi (survole ou cible) a portee
};
CombatScreen combatScreen(entt::registry& registry, sf::Vector2u windowSize);

// Que trouve-t-on sous ce pixel ? None : le clic est pour la carte.
Hit hitTest(entt::registry& registry, sf::Vector2u windowSize, sf::Vector2i pixel);

// Bouton de l ecran de fin de combat (Continuer / Recommencer), centre.
sf::FloatRect resultButtonRect(sf::Vector2u windowSize);

// Boite de dialogue : en bas, entre les deux panneaux.
sf::FloatRect dialogueBoxRect(sf::Vector2u windowSize);

} // namespace pe::Interface
