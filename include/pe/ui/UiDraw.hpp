#pragma once

#include "pe/components/MapComponents.hpp"

#include <SFML/Graphics/Color.hpp>
#include <SFML/Graphics/Font.hpp>
#include <SFML/Graphics/Rect.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <entt/entity/registry.hpp>

#include <string>

// Outils de dessin communs a toute l'interface (coordonnees ecran).
namespace pe::UiDraw {

// --- Couleurs : bleu = joueur, rouge = ennemi ---
inline const sf::Color kPanelColor(18, 22, 34, 235);
inline const sf::Color kBoxColor(34, 40, 58, 230);
inline const sf::Color kLineColor(70, 78, 100);
inline const sf::Color kTextColor(235, 238, 245);
inline const sf::Color kDimTextColor(150, 158, 178);
inline const sf::Color kAllyColor(90, 150, 255);
inline const sf::Color kEnemyColor(240, 90, 90);
inline const sf::Color kYellowColor(255, 220, 60);

// Barre de PV : la meme taille partout, pour comparer deux barres sans erreur d'arrondi.
inline constexpr float kHpBarWidth = 150.f;
inline constexpr float kHpLineWidth = 268.f; // "PV [barre] 999 / 999"

// Ou dessiner, et avec quelle police (nullptr = interface sans texte).
struct Canvas {
    sf::RenderTarget& target;
    const sf::Font* font;
};
const sf::Font* uiFont(entt::registry& registry);
Canvas canvas(entt::registry& registry, sf::RenderTarget& target);

void rect(const Canvas& c, sf::Vector2f pos, sf::Vector2f size, sf::Color fill,
          sf::Color outline = sf::Color::Transparent, float thickness = 1.f);
void gradientRect(const Canvas& c, sf::FloatRect box, sf::Color left, sf::Color right); // degrade horizontal
void corners(const Canvas& c, sf::FloatRect box, sf::Color color);                      // un angle a chaque coin
void separator(const Canvas& c, sf::Vector2f pos, float width);

// Textes en UTF-8 (accents des noms).
void text(const Canvas& c, const std::string& utf8, sf::Vector2f pos, unsigned size, sf::Color color = kTextColor);
void textRight(const Canvas& c, const std::string& utf8, sf::Vector2f rightTop, unsigned size,
               sf::Color color = kTextColor);
void textCenter(const Canvas& c, const std::string& utf8, sf::FloatRect box, unsigned size,
                sf::Color color = kTextColor);

// Le texte s'il tient dans maxWidth, sinon son debut suivi de "...".
std::string fitText(const sf::Font* font, const std::string& utf8, unsigned size, float maxWidth);

// La seule barre de PV de l'interface : "PV [barre] 10 / 17", kHpLineWidth de large.
// A 0 PV, "KO" est ecrit sur la barre vide.
void hpBar(const Canvas& c, sf::Vector2f pos, int hp, int maxHp);

// Une icone a sa taille exacte (kIconSize), ou `label` en texte si l'image manque.
inline constexpr sf::Vector2f kIconSize{64.f, 28.f};
void icon(const Canvas& c, const sf::Texture* texture, const std::string& label, sf::Vector2f pos);

// Debug : "Case (5, 8)      Sol". Rien si la case n'existe pas.
void tileLine(const Canvas& c, entt::registry& registry, entt::entity tile, sf::Vector2f pos, float width);

} // namespace pe::UiDraw
