#pragma once

#include <SFML/System/String.hpp>
#include <entt/entity/entity.hpp>

namespace pe {

// Une replique ouverte : une entite (une seule a la fois), detruite quand on la ferme.
// Elle porte aussi un verrou (InputLock) : tout ce qui attend InputLock attend le dialogue.
struct DialogueLine {
    entt::entity speaker = entt::null; // qui parle ; entt::null = narrateur (pas de portrait ni de nom)
    sf::String text;                   // UTF-32 : une lettre accentuee = un caractere
    float revealed = 0.f;              // nombre de lettres affichees (avance avec le temps)
};

} // namespace pe
