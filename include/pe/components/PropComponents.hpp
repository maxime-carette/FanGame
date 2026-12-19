#pragma once

#include <SFML/Graphics/Rect.hpp>
#include <SFML/System/Vector2.hpp>

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace sf { class Texture; }

namespace pe {

// Ou un decor est dessine, et en quelles coordonnees.
enum class PropLayer {
    Map,    // en pixels de la carte ; dessine AVEC les pokemon, trie par profondeur ; suit la camera (et tremble)
    Screen, // en pixels de la zone de carte a l'ecran ((0,0) = son coin haut-gauche) ; par-dessus la carte et
            // les pokemon, sous l'interface ; ne suit ni la camera, ni le zoom, ni le tremblement
};

// Comment un decor va d'un point a un autre.
enum class PropEasing {
    Linear,
    Fall, // part doucement et accelere (un rocher qui tombe)
};

// Donnee pure : un decor, lu dans res/props/<nom>/prop.json. Partage par toutes ses entites.
struct PropDef {
    std::string name;
    const sf::Texture* sheet = nullptr;
    sf::Vector2i frameSize;       // taille d'une image (toute l'image s'il n'y en a qu'une)
    std::vector<float> durations; // secondes par image ; vide = une seule image fixe
    bool loop = true;
    sf::Vector2f origin;          // point de l'image pose sur la position (pixels de l'image)
    float scale = 1.f;            // taille d'affichage des decors d'ecran (un decor de carte suit le zoom)
};

// Dans registry.ctx() : les decors deja lus, par nom. unique_ptr : l'adresse d'un PropDef ne bouge jamais.
struct PropLibrary {
    PropLibrary() = default;
    PropLibrary(const PropLibrary&) = delete;
    PropLibrary& operator=(const PropLibrary&) = delete;
    PropLibrary(PropLibrary&&) = default;
    PropLibrary& operator=(PropLibrary&&) = default;

    std::unordered_map<std::string, std::unique_ptr<PropDef>> byName;
};

// Un decor pose dans le stage (porte aussi StageEntity et PropName).
struct Prop {
    const PropDef* def = nullptr;
    sf::Vector2f position;
    PropLayer layer = PropLayer::Map;
    int frame = 0;
    float elapsed = 0.f;
    bool finished = false; // animation non bouclee arrivee au bout
    float alpha = 1.f;     // opacite : 0 = invisible, 1 = opaque
};

// L'opacite du decor va de `from` a `to`.
struct PropFade {
    float from = 1.f;
    float to = 1.f;
    float duration = 0.f;
    float elapsed = 0.f;
};

// Le decor se deplace de `from` a `to` ; retire a l'arrivee.
struct PropMotion {
    sf::Vector2f from;
    sf::Vector2f to;
    float duration = 0.f;
    float elapsed = 0.f;
    PropEasing easing = PropEasing::Linear;
};

// Le nom donne au decor par le script ou map.json ("r1", "portail"), pour le retrouver.
struct PropName {
    std::string id;
};

} // namespace pe
