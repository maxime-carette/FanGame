#pragma once

#include <SFML/Graphics/Rect.hpp>

#include <array>
#include <cstddef>
#include <optional>

namespace sf { class Texture; }

namespace pe {

// Les 20 expressions des planches de portraits Donjon Mystere (format SpriteCollab),
// dans l'ordre de la planche : index = ligne * 5 + colonne.
enum class Expression {
    Normal, Happy, Pain, Angry, Worried,
    Sad, Crying, Shouting, TearyEyed, Determined,
    Joyous, Inspired, Surprised, Dizzy, Special0,
    Special1, Sigh, Stunned, Special2, Special3,
    Count
};

inline constexpr std::size_t kExpressionCount = static_cast<std::size_t>(Expression::Count);

// Portrait du pokemon : la planche entiere + le rectangle de chaque expression dessinee.
// Seules les lignes 0-3 (regard vers la droite) sont chargees ; vers la gauche = miroir.
struct PokemonPortrait {
    const sf::Texture* sheet = nullptr;
    std::array<std::optional<sf::IntRect>, kExpressionCount> faces; // vide = pas dessinee
    Expression current = Expression::Normal;                       // toujours une expression presente
};

} // namespace pe
