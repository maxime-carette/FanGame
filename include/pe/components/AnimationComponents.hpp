#pragma once

#include <SFML/Graphics/Rect.hpp>
#include <entt/entity/entity.hpp>

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <unordered_map>
#include <vector>

namespace sf { class Texture; }

namespace pe {

// Animations chargees (une seule struct de donnees pour toutes : AnimationClip).
enum class AnimId { Idle, Walk, Faint, Hop, Sleep, KnockedOut, Count };
inline constexpr std::size_t kAnimCount = static_cast<std::size_t>(AnimId::Count);

// = ligne dans les planches Donjon Mystere.
enum class Direction { Down, DownRight, Right, UpRight, Up, UpLeft, Left, DownLeft };

// Donnee pure : une animation d'une espece.
struct AnimationClip {
    const sf::Texture* sheet = nullptr;
    sf::Vector2i frameSize;
    std::vector<float> durations; // secondes par image
    bool loop = true;             // Idle, Walk, Sleep : oui ; Faint, Hop : non
    int rows = 8;                 // lignes de la planche : 8 directions, ou 1 (Sleep : une seule pose, vue de face)
};

// Les animations d'une espece (vide = absente de ses fichiers).
struct AnimationCatalog {
    std::array<std::optional<AnimationClip>, kAnimCount> clips;
};

// Dans registry.ctx() : un catalogue par espece, partage, vit toute la partie.
// unique_ptr -> l'adresse d'un catalogue ne bouge jamais (les Animator gardent un pointeur).
struct AnimationLibrary {
    AnimationLibrary() = default;
    AnimationLibrary(const AnimationLibrary&) = delete;
    AnimationLibrary& operator=(const AnimationLibrary&) = delete;
    AnimationLibrary(AnimationLibrary&&) = default;
    AnimationLibrary& operator=(AnimationLibrary&&) = default;

    std::unordered_map<int, std::unique_ptr<AnimationCatalog>> bySpecies; // cle = id Pokedex
};

// Par pokemon, permanent : quelle image afficher.
struct Animator {
    const AnimationCatalog* catalog = nullptr;
    AnimId current = AnimId::Idle;
    Direction facing = Direction::Down;
    int frame = 0;
    float elapsed = 0.f;
    bool finished = false; // animation non bouclee arrivee au bout
    float speed = 1.f;     // multiplicateur de vitesse (2 = deux fois plus vite)
    bool blocking = false; // joue avec AnimWait::Yes : bloque le joueur jusqu'a la fin
};

// Jouer une animation en faisant attendre le joueur jusqu'a sa fin (Yes) ou non (No).
enum class AnimWait { No, Yes };

// KO en train de tomber : hors carte pour les regles, encore dessine sur `tile`.
struct Fainting {
    entt::entity tile = entt::null;
};

} // namespace pe
