#pragma once

#include <SFML/System/Vector2.hpp>

namespace pe {

// Un evenement de jeu. Le jeu ne lit jamais le materiel (souris, clavier, manette) :
// InputManager le traduit en ces evenements, et le code ne reagit qu'a eux.
struct InputEvent {
    enum class Type {
        Accept,      // valider : clic gauche, Entree, Espace, A
        Cancel,      // annuler : clic droit (sans glisser), Echap, Retour arriere, B
        CursorMove,  // le curseur a bouge : souris, fleches, croix ou stick gauche
        Zoom,        // molette, + / -, gachettes
        Pan,         // deplacer la camera : clic droit maintenu et glisse, stick droit
        ToggleDebug, // grille de debug : F1, View
        Quit,        // la fenetre est fermee
    };

    Type type = Type::Accept;
    sf::Vector2i position; // CursorMove : nouvelle position du curseur (pixels de la fenetre)
    float zoom = 0.f;      // Zoom : nombre de crans (+ = rapprocher)
    sf::Vector2f pan;      // Pan : deplacement de la camera (pixels d'ecran)
};

} // namespace pe
