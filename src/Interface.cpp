// Calque d'interface, par-dessus le jeu, avec la vue par defaut (coordonnees ecran fixes) :
//   - en combat : le bandeau, les fiches et la prevision (une classe chacun, dans pe/ui/) ;
//   - l'ecran de fin de combat ;
//   - la boite de dialogue.
#include "pe/Interface.hpp"

#include "pe/ActionStateHelper.hpp"
#include "pe/CameraHelper.hpp"
#include "pe/CursorHelper.hpp"
#include "pe/DialogueHelper.hpp"
#include "pe/InputLock.hpp"
#include "pe/Layout.hpp"
#include "pe/PortraitHelper.hpp"
#include "pe/Renderer.hpp"
#include "pe/components/DialogueComponents.hpp"
#include "pe/components/PokemonComponents.hpp"
#include "pe/components/StageComponents.hpp"
#include "pe/ui/UiDraw.hpp"

#include <SFML/Graphics/ConvexShape.hpp>
#include <SFML/Graphics/Text.hpp>
#include <SFML/System/Clock.hpp>
#include <SFML/System/Time.hpp>

#include <algorithm>
#include <string>
#include <vector>

namespace pe {

using namespace UiDraw;

// --- Combat : ce qui est a l'ecran -------------------------------------------------------

Interface::CombatScreen Interface::combatScreen(entt::registry& registry, sf::Vector2u windowSize)
{
    CombatScreen screen{StageTitle(registry, windowSize), std::nullopt, std::nullopt, std::nullopt};

    // L'interface est pour le joueur : pendant la phase ennemie, ou le combat fini, on regarde.
    const auto& state = registry.ctx().get<StageState>();
    if (state.phase != Phase::Player || state.outcome != Outcome::None) {
        return screen;
    }

    // Le choisi (Selected / Targeted), sinon celui qu'on survole.
    const entt::entity actor = ActionStateHelper::selected(registry);
    const entt::entity locked = ActionStateHelper::target(registry);
    entt::entity ally = actor;
    entt::entity enemy = locked;
    const entt::entity hovered = CursorHelper::hoveredPokemon(registry);
    if (hovered != entt::null && registry.valid(hovered) && registry.all_of<PokemonInfo>(hovered)) {
        entt::entity& side = registry.all_of<Playable>(hovered) ? ally : enemy;
        if (side == entt::null) {
            side = hovered;
        }
    }

    if (ally != entt::null) {
        screen.ally.emplace(registry, windowSize, ally);
    }
    if (enemy != entt::null) {
        screen.enemy.emplace(registry, windowSize, enemy);
    }
    // Pendant une marche (verrou), l'allie n'est pas encore sur sa nouvelle case : pas de prevision.
    // La camera qui va vers la cible verrouille aussi, mais la prevision reste : elle clignoterait.
    if (actor != entt::null && enemy != entt::null &&
        (!InputLock::isLocked(registry) || CameraHelper::isMoving(registry)) &&
        ActionStateHelper::canAttackTarget(registry, actor, enemy)) {
        screen.prevision.emplace(registry, windowSize, actor, enemy, locked != entt::null);
    }
    return screen;
}

Interface::Hit Interface::hitTest(entt::registry& registry, sf::Vector2u windowSize, sf::Vector2i pixel)
{
    const sf::Vector2f point(pixel);
    const CombatScreen screen = combatScreen(registry, windowSize);
    if (screen.prevision) {
        const Hit hit = screen.prevision->hitTest(point);
        if (hit.kind != Hit::Kind::None) {
            return hit;
        }
    }
    return screen.ally ? screen.ally->hitTest(point) : Hit{};
}

void Renderer::renderInterface(entt::registry& registry, sf::RenderTarget& target)
{
    // Le calque se dessine en coordonnees ecran, independamment de la camera.
    target.setView(target.getDefaultView());
    const auto screen = Interface::combatScreen(registry, target.getSize());

    if (screen.ally) {
        screen.ally->draw(target);
    }
    if (screen.enemy) {
        screen.enemy->draw(target);
    }
    if (screen.prevision) {
        screen.prevision->draw(target);
    }
    screen.title.draw(target);

    // Debug : la case vide survolee (celle d'un pokemon est sur sa fiche).
    if (registry.ctx().get<StageState>().debugOverlay && !screen.ally &&
        CursorHelper::hoveredPokemon(registry) == entt::null) {
        tileLine(canvas(registry, target), registry, CursorHelper::hoveredTile(registry),
                 {16.f, static_cast<float>(target.getSize().y) - 30.f}, Layout::kPanelWidth - 32.f);
    }
}

// --- Fin de combat -------------------------------------------------------------------------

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
    const Canvas p = canvas(registry, target);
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
    const Canvas p = canvas(registry, target);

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
    if (p.font) {
        const float maxWidth = box.position.x + box.size.x - 24.f - textX;
        std::size_t remaining = static_cast<std::size_t>(line.revealed);
        float y = textY;
        for (const auto& full : wrapText(*p.font, line.text, kDialogueTextSize, maxWidth)) {
            if (remaining == 0) {
                break;
            }
            const std::size_t shown = std::min(remaining, full.getSize());
            sf::Text t(*p.font, full.substring(0, shown), kDialogueTextSize);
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
        arrow.setFillColor(kYellowColor);
        target.draw(arrow);
    }
}

} // namespace pe
