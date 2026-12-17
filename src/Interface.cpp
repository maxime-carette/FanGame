// Calque d'interface : panneau gauche (allies) | carte | panneau droit (ennemis).
// Dessine par-dessus le jeu avec la vue par defaut (coordonnees ecran fixes).
//
// Panneau gauche : l'allie Selected s'il y en a un, sinon l'allie survole.
// Panneau droit  : l'ennemi Targeted s'il y en a un, sinon l'ennemi survole
//                  (+ prevision de combat si un allie est selectionne).
#include "pe/Interface.hpp"

#include "pe/ActionStateHelper.hpp"
#include "pe/AttackHelper.hpp"
#include "pe/CursorHelper.hpp"
#include "pe/DialogueHelper.hpp"
#include "pe/Layout.hpp"
#include "pe/PortraitHelper.hpp"
#include "pe/Renderer.hpp"
#include "pe/Resources.hpp"
#include "pe/components/ActionComponents.hpp"
#include "pe/components/CombatComponents.hpp"
#include "pe/components/DialogueComponents.hpp"
#include "pe/components/MapComponents.hpp"
#include "pe/components/MoveComponents.hpp"
#include "pe/components/PokemonComponents.hpp"
#include "pe/components/StageComponents.hpp"

#include <SFML/Graphics/ConvexShape.hpp>
#include <SFML/Graphics/RectangleShape.hpp>
#include <SFML/System/Clock.hpp>
#include <SFML/System/Time.hpp>
#include <SFML/Graphics/Sprite.hpp>
#include <SFML/Graphics/Text.hpp>

#include <algorithm>
#include <string>
#include <vector>

namespace pe {

namespace {

// --- Placement (partage entre dessin et clic) ------------------------------

constexpr float kPadding = 16.f;

// Panneau gauche
constexpr float kBannerHeight = 64.f;
constexpr float kLeftDetailsTop = 76.f;
constexpr float kLeftTileLineY = 274.f;
constexpr float kStateLineY = 296.f;
constexpr float kMovesTitleY = 336.f;
constexpr float kMovesTop = 364.f;
constexpr float kMoveSlotHeight = 68.f;
constexpr float kMoveSlotGap = 8.f;

// Panneau droit
constexpr float kRightTitleY = 12.f;
constexpr float kRightDetailsTop = 44.f;
constexpr float kRightTileLineY = 242.f;
constexpr float kForecastTop = 272.f;
constexpr float kAttackButtonY = 400.f;
constexpr float kAttackButtonHeight = 40.f;
constexpr float kLastCombatTop = 590.f;

const sf::Color kPanelColor(18, 22, 34, 235);
const sf::Color kBoxColor(34, 40, 58, 230);
const sf::Color kTextColor(235, 238, 245);
const sf::Color kDimTextColor(150, 158, 178);
const sf::Color kAllyColor(90, 150, 255);
const sf::Color kEnemyColor(240, 90, 90);
const sf::Color kEquippedColor(255, 220, 60);

// Contexte de dessin d'un panneau.
struct Panel {
    sf::RenderTarget& target;
    const sf::Font* font;
    float x;      // bord gauche du panneau
    float width;
};

void rect(const Panel& p, sf::Vector2f pos, sf::Vector2f size, sf::Color fill,
          sf::Color outline = sf::Color::Transparent, float thickness = 1.f)
{
    sf::RectangleShape shape(size);
    shape.setPosition(pos);
    shape.setFillColor(fill);
    if (outline != sf::Color::Transparent) {
        shape.setOutlineColor(outline);
        shape.setOutlineThickness(-thickness);
    }
    p.target.draw(shape);
}

// Texte UTF-8 (accents des noms). Ne fait rien sans police.
void text(const Panel& p, const std::string& utf8, sf::Vector2f pos, unsigned size, sf::Color color = kTextColor)
{
    if (!p.font) {
        return;
    }
    sf::Text t(*p.font, sf::String::fromUtf8(utf8.begin(), utf8.end()), size);
    t.setPosition(pos);
    t.setFillColor(color);
    p.target.draw(t);
}

void textRight(const Panel& p, const std::string& utf8, sf::Vector2f rightTop, unsigned size,
               sf::Color color = kTextColor)
{
    if (!p.font) {
        return;
    }
    sf::Text t(*p.font, sf::String::fromUtf8(utf8.begin(), utf8.end()), size);
    t.setPosition({rightTop.x - t.getLocalBounds().size.x - t.getLocalBounds().position.x, rightTop.y});
    t.setFillColor(color);
    p.target.draw(t);
}

void textCenter(const Panel& p, const std::string& utf8, sf::FloatRect box, unsigned size, sf::Color color)
{
    if (!p.font) {
        return;
    }
    sf::Text t(*p.font, sf::String::fromUtf8(utf8.begin(), utf8.end()), size);
    const auto bounds = t.getLocalBounds();
    t.setPosition({box.position.x + (box.size.x - bounds.size.x) / 2.f - bounds.position.x,
                   box.position.y + (box.size.y - bounds.size.y) / 2.f - bounds.position.y});
    t.setFillColor(color);
    p.target.draw(t);
}

void separator(const Panel& p, float y)
{
    rect(p, {p.x + kPadding, y}, {p.width - 2.f * kPadding, 1.f}, sf::Color(70, 78, 100));
}

std::string tileLabel(TileModifier modifier)
{
    switch (modifier) {
    case TileModifier::None:     return "Sol";
    case TileModifier::Attack:   return "Bonus attaque";
    case TileModifier::SpAttack: return "Bonus attaque spé.";
    case TileModifier::Defense:  return "Bonus défenses";
    case TileModifier::Heal:     return "Soin";
    case TileModifier::Wall:     return "Mur (infranchissable)";
    case TileModifier::Water:    return "Eau (infranchissable)";
    }
    return "";
}

std::string rangeLabel(const MoveInfo& move)
{
    return move.rangeMin == move.rangeMax ? std::to_string(move.rangeMin)
                                          : std::to_string(move.rangeMin) + "-" + std::to_string(move.rangeMax);
}

bool validPokemon(entt::registry& registry, entt::entity e)
{
    return e != entt::null && registry.valid(e) && registry.all_of<PokemonInfo>(e);
}

bool isAlly(entt::registry& registry, entt::entity e)
{
    return validPokemon(registry, e) && registry.all_of<Playable>(e);
}

sf::FloatRect slotRect(float panelX, float top, int index);

// --- Blocs communs ----------------------------------------------------------

void statLine(const Panel& p, const std::string& label, int value, sf::Vector2f pos)
{
    text(p, label, pos, 14, kDimTextColor);
    textRight(p, std::to_string(value), {pos.x + 120.f, pos.y}, 14);
}

// Portrait, nom, PV, stats. Hauteur fixe (198 px) pour que les blocs suivants ne bougent pas.
void drawPokemonDetails(entt::registry& registry, const Panel& p, entt::entity pokemon, float y)
{
    const auto& info = registry.get<PokemonInfo>(pokemon);
    const auto& stats = registry.get<PokemonStats>(pokemon);
    const bool playable = registry.all_of<Playable>(pokemon);
    const float x = p.x + kPadding;

    // Portrait : expression courante, x2. Les ennemis (panneau droit) regardent vers la gauche (miroir).
    rect(p, {x, y}, {80.f, 80.f}, kBoxColor, playable ? kAllyColor : kEnemyColor);
    PortraitHelper::draw(registry, pokemon, p.target, {x, y}, 2.f, !playable);

    const float tx = x + 96.f;
    text(p, info.name, {tx, y}, 20);
    text(p, "Niv. " + std::to_string(info.level), {tx, y + 28.f}, 14, kDimTextColor);
    text(p, playable ? "Allié" : "Ennemi", {tx + 64.f, y + 28.f}, 14, playable ? kAllyColor : kEnemyColor);
    if (registry.all_of<HasActed>(pokemon)) {
        text(p, "A déjà joué", {tx, y + 50.f}, 14, kDimTextColor);
    }
    y += 92.f;

    // Barre de PV
    const float barWidth = p.width - 2.f * kPadding;
    const float ratio = stats.maxHp > 0 ? std::clamp(static_cast<float>(stats.hp) / stats.maxHp, 0.f, 1.f) : 0.f;
    text(p, "PV", {x, y}, 14, kDimTextColor);
    textRight(p, std::to_string(stats.hp) + " / " + std::to_string(stats.maxHp), {x + barWidth, y}, 14);
    y += 22.f;
    rect(p, {x, y}, {barWidth, 8.f}, sf::Color(50, 55, 70));
    const sf::Color hpColor = ratio > 0.5f ? sf::Color(80, 210, 110)
                            : ratio > 0.2f ? sf::Color(240, 200, 60) : sf::Color(235, 70, 70);
    rect(p, {x, y}, {barWidth * ratio, 8.f}, hpColor);
    y += 18.f;

    // Stats sur deux colonnes
    const float col2 = x + 140.f;
    statLine(p, "Attaque", stats.attack, {x, y});
    statLine(p, "Att. spé.", stats.spAttack, {col2, y});
    y += 20.f;
    statLine(p, "Défense", stats.defense, {x, y});
    statLine(p, "Déf. spé.", stats.spDefense, {col2, y});
    y += 20.f;
    statLine(p, "Vitesse", stats.speed, {x, y});
    statLine(p, "Mouvement", info.movePoints, {col2, y});
}

void drawTileLine(entt::registry& registry, const Panel& p, entt::entity tile, float y)
{
    if (tile == entt::null || !registry.valid(tile)) {
        return;
    }
    const auto& info = registry.get<TileInfo>(tile);
    text(p, "Case (" + std::to_string(info.pos.x) + ", " + std::to_string(info.pos.y) + ")", {p.x + kPadding, y},
         14, kDimTextColor);
    textRight(p, tileLabel(info.modifier), {p.x + p.width - kPadding, y}, 14);
}

// --- Panneau gauche : acteur ---------------------------------------------------

void drawBanner(entt::registry& registry, const Panel& p)
{
    const auto& state = registry.ctx().get<StageState>();
    if (state.outcome != Outcome::None) {
        const bool victory = state.outcome == Outcome::Victory;
        rect(p, {p.x, 0.f}, {p.width, kBannerHeight}, victory ? sf::Color(30, 120, 60, 240) : sf::Color(120, 20, 30, 240));
        text(p, victory ? "Victoire !" : "Défaite...", {p.x + kPadding, 8.f}, 24);
        text(p, "Tour " + std::to_string(state.turn), {p.x + kPadding, 38.f}, 14, kTextColor);
        return;
    }

    const bool player = state.phase == Phase::Player;
    rect(p, {p.x, 0.f}, {p.width, kBannerHeight}, player ? sf::Color(30, 60, 130, 230) : sf::Color(120, 30, 40, 230));
    text(p, "Tour " + std::to_string(state.turn), {p.x + kPadding, 8.f}, 22);
    text(p, player ? "Phase joueur" : "Phase ennemie", {p.x + kPadding, 36.f}, 16);
    if (player) {
        int total = 0, acted = 0;
        for (auto [entity, info] : registry.view<PokemonInfo, Playable>().each()) {
            if (info.tile == entt::null) {
                continue;
            }
            ++total;
            acted += registry.all_of<HasActed>(entity) ? 1 : 0;
        }
        textRight(p, std::to_string(acted) + " / " + std::to_string(total) + " ont joué",
                  {p.x + p.width - kPadding, 38.f}, 14, kDimTextColor);
    }
}

void drawStateLine(entt::registry& registry, const Panel& p, entt::entity pokemon)
{
    const float x = p.x + kPadding;
    switch (ActionStateHelper::stateOf(registry, pokemon)) {
    case ActionState::Idle:
        text(p, "Peut se déplacer ou attaquer", {x, kStateLineY}, 13, kAllyColor);
        text(p, "Valider sur lui : passer son tour", {x, kStateLineY + 16.f}, 12, kDimTextColor);
        break;
    case ActionState::Moved:
        text(p, "Déplacé : attaquer ou passer", {x, kStateLineY}, 13, kAllyColor);
        text(p, "Annuler : revenir avant le déplacement", {x, kStateLineY + 16.f}, 12, kDimTextColor);
        break;
    case ActionState::End:
        text(p, "A fini son tour", {x, kStateLineY}, 13, kDimTextColor);
        break;
    }
}

// Case de la i-eme attaque d'une liste qui commence a `top` dans le panneau `panelX`.
sf::FloatRect slotRect(float panelX, float top, int index)
{
    return sf::FloatRect({panelX + kPadding, top + static_cast<float>(index) * (kMoveSlotHeight + kMoveSlotGap)},
                         {Layout::kPanelWidth - 2.f * kPadding, kMoveSlotHeight});
}

// Liste des attaques : titre a `titleY`, cases en dessous. `clickable` = attaques de l'allie selectionne.
void drawMoveList(entt::registry& registry, const Panel& p, entt::entity pokemon, float titleY, bool clickable)
{
    const auto& pool = registry.get<PokemonMovePool>(pokemon);
    separator(p, titleY - 8.f);
    text(p, "Attaques", {p.x + kPadding, titleY}, 16);
    if (clickable) {
        textRight(p, "valider = équiper", {p.x + p.width - kPadding, titleY + 3.f}, 12, kDimTextColor);
    }

    for (int i = 0; i < pool.count; ++i) {
        const auto& move = registry.get<MoveInfo>(pool.moves[i]);
        const sf::FloatRect box = slotRect(p.x, titleY + (kMovesTop - kMovesTitleY), i);
        const float x = box.position.x;
        const float y = box.position.y;
        const float w = box.size.x;
        const bool equipped = i == pool.equipped;
        const bool empty = move.pp <= 0;

        rect(p, box.position, box.size, kBoxColor, equipped ? kEquippedColor : sf::Color::Transparent,
             equipped ? 2.f : 1.f);
        const bool physical = move.category == MoveCategory::Physical;
        const sf::Color catColor = physical ? sf::Color(240, 140, 60) : sf::Color(110, 150, 255);
        rect(p, {x, y}, {4.f, box.size.y}, catColor);

        const sf::Color main = empty ? kDimTextColor : kTextColor;
        text(p, move.name, {x + 12.f, y + 5.f}, 16, main);
        textRight(p, equipped ? "Équipée" : (physical ? "Physique" : "Spéciale"), {x + w - 8.f, y + 7.f}, 13,
                  equipped ? kEquippedColor : catColor);
        text(p, "Puissance " + std::to_string(move.power), {x + 12.f, y + 28.f}, 13, kDimTextColor);
        textRight(p, "Précision " + std::to_string(move.accuracy), {x + w - 8.f, y + 28.f}, 13, kDimTextColor);
        text(p, "PP " + std::to_string(move.pp) + " / " + std::to_string(move.maxPp), {x + 12.f, y + 46.f}, 13,
             empty ? kEnemyColor : kDimTextColor);
        textRight(p, "Portée " + rangeLabel(move), {x + w - 8.f, y + 46.f}, 13, kDimTextColor);
    }
}

void drawLeftPanel(entt::registry& registry, const Panel& p)
{
    rect(p, {p.x, 0.f}, {p.width, static_cast<float>(p.target.getSize().y)}, kPanelColor);
    rect(p, {p.x + p.width - 2.f, 0.f}, {2.f, static_cast<float>(p.target.getSize().y)}, sf::Color(70, 78, 100));
    drawBanner(registry, p);

    // Allies uniquement : le Selected s'il y en a un, sinon l'allie survole.
    const entt::entity chosen = ActionStateHelper::selected(registry);
    const auto& mouse = CursorHelper::get(registry);
    entt::entity pokemon = chosen;
    if (pokemon == entt::null && isAlly(registry, mouse.hoveredPokemon)) {
        pokemon = mouse.hoveredPokemon;
    }

    // Case : celle de l'allie affiche, ou la case vide survolee.
    entt::entity tile = entt::null;
    if (pokemon != entt::null) {
        tile = registry.get<PokemonInfo>(pokemon).tile;
    } else if (mouse.hoveredPokemon == entt::null) {
        tile = mouse.hoveredTile;
    }

    if (pokemon != entt::null) {
        drawPokemonDetails(registry, p, pokemon, kLeftDetailsTop);
    }
    drawTileLine(registry, p, tile, kLeftTileLineY);
    if (chosen != entt::null) {
        drawStateLine(registry, p, chosen);
    }
    if (pokemon != entt::null) {
        drawMoveList(registry, p, pokemon, kMovesTitleY, chosen != entt::null);
    }
}

// --- Panneau droit : cible ---------------------------------------------------------

void drawForecast(entt::registry& registry, const Panel& p, entt::entity attacker, entt::entity defender,
                  bool locked)
{
    const float x = p.x + kPadding;
    const float right = p.x + p.width - kPadding;
    separator(p, kForecastTop - 6.f);

    if (!ActionStateHelper::canAttackTarget(registry, attacker, defender)) {
        text(p, "Hors de portée de l'attaque équipée", {x, kForecastTop + 4.f}, 13, kDimTextColor);
        return;
    }

    const entt::entity move = AttackHelper::equippedMove(registry, attacker);
    const auto f = AttackHelper::forecast(registry, attacker, move, defender);
    const auto& defenderStats = registry.get<PokemonStats>(defender);
    const auto& attackerStats = registry.get<PokemonStats>(attacker);

    text(p, "Prévision : " + registry.get<MoveInfo>(move).name, {x, kForecastTop + 4.f}, 15);
    text(p, "Dégâts " + std::to_string(f.damage), {x, kForecastTop + 28.f}, 14);
    textRight(p, "Précision " + std::to_string(f.hitChance) + " %", {right, kForecastTop + 28.f}, 14);
    text(p, "PV cible", {x, kForecastTop + 50.f}, 14, kDimTextColor);
    textRight(p, std::to_string(defenderStats.hp) + " -> " + std::to_string(f.defenderHpAfter) +
                     (f.defenderHpAfter == 0 ? "  KO" : ""),
              {right, kForecastTop + 50.f}, 14, f.defenderHpAfter == 0 ? kEquippedColor : kTextColor);

    if (f.counter && f.defenderHpAfter > 0) {
        const int after = std::max(0, attackerStats.hp - f.counterDamage);
        text(p, "Riposte : " + registry.get<MoveInfo>(f.counterMove).name, {x, kForecastTop + 72.f}, 14, kEnemyColor);
        textRight(p, std::to_string(f.counterDamage) + " (" + std::to_string(f.counterHitChance) + " %)",
                  {right, kForecastTop + 72.f}, 14, kEnemyColor);
        text(p, "Tes PV", {x, kForecastTop + 94.f}, 14, kDimTextColor);
        textRight(p, std::to_string(attackerStats.hp) + " -> " + std::to_string(after), {right, kForecastTop + 94.f},
                  14);
    } else {
        text(p, f.counter ? "Pas de riposte (KO)" : "Pas de riposte", {x, kForecastTop + 72.f}, 14, kDimTextColor);
    }

    if (locked) {
        const sf::FloatRect button = Interface::attackButtonRect(p.target.getSize());
        rect(p, button.position, button.size, sf::Color(180, 50, 50, 240), sf::Color(255, 130, 130), 2.f);
        textCenter(p, "Attaquer", button, 18, kTextColor);
        text(p, "ou clique encore sur la cible", {x, kAttackButtonY + kAttackButtonHeight + 8.f}, 12, kDimTextColor);
    } else {
        text(p, "Valider sur l'ennemi pour le cibler", {x, kAttackButtonY + 10.f}, 13, kDimTextColor);
    }
}

void drawLastCombat(entt::registry& registry, const Panel& p)
{
    const auto& last = registry.ctx().get<LastCombat>();
    if (!last.valid) {
        return;
    }
    const float x = p.x + kPadding;
    separator(p, kLastCombatTop - 6.f);
    text(p, "Dernier combat", {x, kLastCombatTop}, 15);
    text(p, last.attacker + " : " + last.move + " -> " + last.defender, {x, kLastCombatTop + 24.f}, 13);

    const auto& r = last.result;
    std::string line = r.hit ? "Touché : " + std::to_string(r.damage) + " dégâts" : "Raté";
    if (r.defenderKo) {
        line += "  -  KO !";
    }
    text(p, line, {x, kLastCombatTop + 44.f}, 13, r.hit ? kTextColor : kDimTextColor);

    std::string counter = "Pas de riposte";
    if (r.countered) {
        counter = "Riposte " + last.counterMove + " : " +
                  (r.counterHit ? std::to_string(r.counterDamage) + " dégâts" : "ratée");
        if (r.attackerKo) {
            counter += "  -  KO !";
        }
    }
    text(p, counter, {x, kLastCombatTop + 64.f}, 13, r.countered ? kEnemyColor : kDimTextColor);
}

void drawRightPanel(entt::registry& registry, const Panel& p)
{
    rect(p, {p.x, 0.f}, {p.width, static_cast<float>(p.target.getSize().y)}, kPanelColor);
    rect(p, {p.x, 0.f}, {2.f, static_cast<float>(p.target.getSize().y)}, sf::Color(70, 78, 100));
    drawLastCombat(registry, p);

    // Ennemis uniquement : le Targeted s'il y en a un, sinon l'ennemi survole.
    const entt::entity locked = ActionStateHelper::target(registry);
    const auto& mouse = CursorHelper::get(registry);
    entt::entity enemy = locked;
    if (enemy == entt::null && validPokemon(registry, mouse.hoveredPokemon) && !isAlly(registry, mouse.hoveredPokemon)) {
        enemy = mouse.hoveredPokemon;
    }
    if (enemy == entt::null) {
        return;
    }

    text(p, locked != entt::null ? "Cible" : "Ennemi", {p.x + kPadding, kRightTitleY}, 16,
         locked != entt::null ? kEnemyColor : kDimTextColor);
    drawPokemonDetails(registry, p, enemy, kRightDetailsTop);
    drawTileLine(registry, p, registry.get<PokemonInfo>(enemy).tile, kRightTileLineY);

    // Un allie est selectionne : prevision du combat. Sinon : les attaques de l'ennemi.
    const entt::entity actor = ActionStateHelper::selected(registry);
    if (actor != entt::null) {
        drawForecast(registry, p, actor, enemy, locked != entt::null);
    } else {
        drawMoveList(registry, p, enemy, kForecastTop, false);
    }
}

} // namespace

// --- Placement et clic ---------------------------------------------------------------

namespace Interface {

sf::FloatRect moveSlotRect(sf::Vector2u /*windowSize*/, int index)
{
    return slotRect(0.f, kMovesTop, index); // meme calcul que le dessin du panneau gauche
}

sf::FloatRect attackButtonRect(sf::Vector2u windowSize)
{
    return sf::FloatRect({Layout::rightPanelLeft(windowSize) + kPadding, kAttackButtonY},
                         {Layout::kPanelWidth - 2.f * kPadding, kAttackButtonHeight});
}

Hit hitTest(entt::registry& registry, sf::Vector2u windowSize, sf::Vector2i pixel)
{
    const sf::Vector2f point(static_cast<float>(pixel.x), static_cast<float>(pixel.y));
    const entt::entity actor = ActionStateHelper::selected(registry);
    if (actor == entt::null) {
        return {};
    }

    const int count = registry.get<PokemonMovePool>(actor).count;
    for (int i = 0; i < count; ++i) {
        if (moveSlotRect(windowSize, i).contains(point)) {
            return {Hit::Kind::MoveSlot, i};
        }
    }

    const entt::entity locked = ActionStateHelper::target(registry);
    if (locked != entt::null && ActionStateHelper::canAttackTarget(registry, actor, locked) &&
        attackButtonRect(windowSize).contains(point)) {
        return {Hit::Kind::AttackButton, -1};
        }
    return {};
}

} // namespace Interface

void Renderer::renderInterface(entt::registry& registry, sf::RenderTarget& target)
{
    // Le calque se dessine en coordonnees ecran, independamment de la camera.
    target.setView(target.getDefaultView());
    const sf::Vector2u size = target.getSize();
    const auto* ui = registry.ctx().find<UiResources>();
    const sf::Font* font = ui && ui->font ? &*ui->font : nullptr;

    drawLeftPanel(registry, Panel{target, font, 0.f, Layout::kPanelWidth});
    drawRightPanel(registry, Panel{target, font, Layout::rightPanelLeft(size), Layout::kPanelWidth});
}


sf::FloatRect Interface::resultButtonRect(sf::Vector2u windowSize)
{
    const sf::Vector2f size{240.f, 48.f};
    return sf::FloatRect({(static_cast<float>(windowSize.x) - size.x) / 2.f, static_cast<float>(windowSize.y) / 2.f + 30.f},
                         size);
}

void Renderer::drawStageResult(entt::registry& registry, sf::RenderTarget& target, Outcome outcome, bool hover)
{
    target.setView(target.getDefaultView());
    const sf::Vector2u size = target.getSize();
    const auto* ui = registry.ctx().find<UiResources>();
    const sf::Font* font = ui && ui->font ? &*ui->font : nullptr;
    const Panel p{target, font, 0.f, static_cast<float>(size.x)};
    const bool victory = outcome != Outcome::Defeat;

    // Voile sombre sur le stage, titre, bouton.
    rect(p, {0.f, 0.f}, sf::Vector2f(size), sf::Color(0, 0, 0, 150));
    const sf::FloatRect title({0.f, static_cast<float>(size.y) / 2.f - 70.f}, {static_cast<float>(size.x), 80.f});
    textCenter(p, victory ? "Victoire !" : "Défaite...", title, 56,
               victory ? sf::Color(120, 230, 140) : sf::Color(255, 110, 110));

    const sf::FloatRect button = Interface::resultButtonRect(size);
    const sf::Color fill = victory ? sf::Color(40, 120, 70, 240) : sf::Color(150, 45, 45, 240);
    rect(p, button.position, button.size, hover ? fill + sf::Color(30, 30, 30, 0) : fill,
         sf::Color(255, 255, 255, hover ? 255 : 140), 2.f);
    textCenter(p, victory ? "Continuer" : "Recommencer", button, 22, kTextColor);
}


// --- Boite de dialogue -------------------------------------------------------------------

namespace {

constexpr float kDialogueHeight = 150.f;
constexpr float kDialogueMargin = 12.f;
constexpr unsigned kDialogueTextSize = 18;

// Coupe le texte complet en lignes qui tiennent dans `maxWidth` (mot par mot).
// On coupe une seule fois le texte entier : un mot ne saute pas de ligne pendant qu'il s'affiche.
std::vector<sf::String> wrapText(const sf::Font& font, const sf::String& textToWrap, unsigned size, float maxWidth)
{
    std::vector<sf::String> lines;
    sf::String line;
    sf::String word;
    auto widthOf = [&](const sf::String& s) { return sf::Text(font, s, size).getLocalBounds().size.x; };
    auto flushWord = [&]() {
        if (word.isEmpty()) {
            return;
        }
        const sf::String candidate = line.isEmpty() ? word : line + " " + word;
        if (!line.isEmpty() && widthOf(candidate) > maxWidth) {
            lines.push_back(line);
            line = word;
        } else {
            line = candidate;
        }
        word.clear();
    };
    for (std::size_t i = 0; i < textToWrap.getSize(); ++i) {
        const char32_t c = textToWrap[i];
        if (c == U' ') {
            flushWord();
        } else if (c == U'\n') {
            flushWord();
            lines.push_back(line);
            line.clear();
        } else {
            word += c;
        }
    }
    flushWord();
    if (!line.isEmpty()) {
        lines.push_back(line);
    }
    return lines;
}

} // namespace

sf::FloatRect Interface::dialogueBoxRect(sf::Vector2u windowSize)
{
    // En bas, entre les deux panneaux (meme quand ils ne sont pas dessines, en cinematique).
    const float x = Layout::mapAreaLeft() + kDialogueMargin;
    const float width = Layout::mapAreaWidth(windowSize) - 2.f * kDialogueMargin;
    const float y = static_cast<float>(windowSize.y) - kDialogueHeight - kDialogueMargin;
    return sf::FloatRect({x, y}, {width, kDialogueHeight});
}

void Renderer::drawDialogue(entt::registry& registry, sf::RenderTarget& target)
{
    const entt::entity entity = DialogueHelper::current(registry);
    if (entity == entt::null) {
        return;
    }
    const auto& line = registry.get<DialogueLine>(entity);
    target.setView(target.getDefaultView());
    const sf::FloatRect box = Interface::dialogueBoxRect(target.getSize());
    const auto* ui = registry.ctx().find<UiResources>();
    const sf::Font* font = ui && ui->font ? &*ui->font : nullptr;
    const Panel p{target, font, box.position.x, box.size.x};

    // Cadre
    rect(p, box.position, box.size, sf::Color(14, 18, 30, 235), sf::Color(210, 220, 255, 220), 2.f);
    rect(p, box.position + sf::Vector2f{4.f, 4.f}, box.size - sf::Vector2f{8.f, 8.f}, sf::Color::Transparent,
         sf::Color(90, 110, 170, 160), 1.f);

    // Portrait + nom (pas pour le narrateur)
    float textX = box.position.x + 18.f;
    float textY = box.position.y + 16.f;
    const bool hasSpeaker = line.speaker != entt::null && registry.valid(line.speaker) &&
                            registry.all_of<PokemonInfo>(line.speaker);
    if (hasSpeaker) {
        const sf::Vector2f portraitPos{box.position.x + 16.f, box.position.y + 16.f};
        const bool ally = registry.all_of<Playable>(line.speaker);
        rect(p, portraitPos, {80.f, 80.f}, kBoxColor, ally ? kAllyColor : kEnemyColor);
        PortraitHelper::draw(registry, line.speaker, target, portraitPos, 2.f, false);
        textX = portraitPos.x + 80.f + 18.f;
        text(p, registry.get<PokemonInfo>(line.speaker).name, {textX, textY - 2.f}, 20, ally ? kAllyColor : kEnemyColor);
        textY += 30.f;
    }

    // Texte revele jusqu'a `revealed` lettres, coupe a la largeur de la boite
    if (font) {
        const float maxWidth = box.position.x + box.size.x - 24.f - textX;
        std::size_t remaining = static_cast<std::size_t>(line.revealed);
        float y = textY;
        for (const auto& full : wrapText(*font, line.text, kDialogueTextSize, maxWidth)) {
            if (remaining == 0) {
                break;
            }
            const std::size_t shown = std::min(remaining, full.getSize());
            sf::Text t(*font, full.substring(0, shown), kDialogueTextSize);
            t.setPosition({textX, y});
            t.setFillColor(kTextColor);
            target.draw(t);
            remaining -= shown;
            remaining -= std::min<std::size_t>(remaining, 1); // l'espace ou le saut de ligne coupe
            y += 26.f;
        }
    }

    // Texte complet : petit triangle qui clignote (Accept pour continuer)
    static sf::Clock blink;
    if (DialogueHelper::isFullyRevealed(registry) && static_cast<int>(blink.getElapsedTime().asSeconds() * 2.f) % 2 == 0) {
        const sf::Vector2f tip{box.position.x + box.size.x - 26.f, box.position.y + box.size.y - 16.f};
        sf::ConvexShape arrow(3);
        arrow.setPoint(0, tip + sf::Vector2f{-8.f, -10.f});
        arrow.setPoint(1, tip + sf::Vector2f{8.f, -10.f});
        arrow.setPoint(2, tip);
        arrow.setFillColor(kEquippedColor);
        target.draw(arrow);
    }
}

} // namespace pe
