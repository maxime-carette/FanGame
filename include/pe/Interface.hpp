#pragma once

#include <SFML/Graphics/Rect.hpp>
#include <SFML/System/Vector2.hpp>
#include <entt/entity/registry.hpp>

// Zones cliquables des panneaux. Les memes fonctions de placement servent au dessin
// (Renderer::renderInterface) et au clic : dessin et clic ne peuvent pas diverger.
namespace pe::Interface {

struct Hit {
    enum class Kind { None, MoveSlot, AttackButton };
    Kind kind = Kind::None;
    int index = -1; // pour MoveSlot : index de l'attaque
};

// Rectangle de la i-eme attaque dans le panneau gauche.
sf::FloatRect moveSlotRect(sf::Vector2u windowSize, int index);

// Rectangle du bouton Attaquer dans le panneau droit.
sf::FloatRect attackButtonRect(sf::Vector2u windowSize);

// Bouton de l ecran de fin de combat (Continuer / Recommencer), centre.
sf::FloatRect resultButtonRect(sf::Vector2u windowSize);

// Boite de dialogue : en bas, entre les deux panneaux.
sf::FloatRect dialogueBoxRect(sf::Vector2u windowSize);

// Que trouve-t-on sous ce pixel ? (attaques : seulement celles de l'allie selectionne ;
// bouton : seulement s'il y a une cible attaquable)
Hit hitTest(entt::registry& registry, sf::Vector2u windowSize, sf::Vector2i pixel);

} // namespace pe::Interface
