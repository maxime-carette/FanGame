#include "pe/ui/PrevisionInfo.hpp"

#include "pe/AttackHelper.hpp"
#include "pe/Layout.hpp"
#include "pe/components/MoveComponents.hpp"
#include "pe/components/PokemonComponents.hpp"
#include "pe/components/StageComponents.hpp"
#include "pe/ui/UiDraw.hpp"

#include <algorithm>
#include <string>

namespace pe {

using namespace UiDraw;

namespace {

constexpr float kMargin = 12.f;        // a gauche et a droite, dans la zone de carte
constexpr float kBottom = Layout::kMapUiMargin;
constexpr float kHoverHeight = 65.f;
constexpr float kLockedHeight = Layout::kPrevisionHeight;
constexpr sf::Vector2f kPadding{18.f, 8.f};
constexpr float kLineHeight = 20.f;
constexpr float kSecondLine = 29.f;    // sous le separateur
constexpr float kColumnGap = 32.f;
constexpr sf::Vector2f kButtonSize{160.f, 28.f};

// Une action : nom, degats, precision, dans une moitie de `width`.
constexpr float kHitWidth = 46.f;
constexpr float kActionGap = 12.f;
constexpr float kNameWidth = 128.f;

} // namespace

PrevisionInfo::PrevisionInfo(entt::registry& registry, sf::Vector2u windowSize, entt::entity attacker,
                             entt::entity defender, bool locked)
    : registry_(registry), attacker_(attacker), defender_(defender), locked_(locked)
{
    const float height = locked ? kLockedHeight : kHoverHeight;
    box_ = sf::FloatRect({Layout::mapAreaLeft() + kMargin, static_cast<float>(windowSize.y) - kBottom - height},
                         {Layout::mapAreaWidth(windowSize) - 2.f * kMargin, height});
}

std::optional<sf::FloatRect> PrevisionInfo::attackButton() const
{
    if (!locked_) {
        return std::nullopt;
    }
    return sf::FloatRect({box_.position.x + (box_.size.x - kButtonSize.x) / 2.f,
                          box_.position.y + box_.size.y - kPadding.y - kButtonSize.y},
                         kButtonSize);
}

Interface::Hit PrevisionInfo::hitTest(sf::Vector2f point) const
{
    using Kind = Interface::Hit::Kind;
    if (!locked_ || !box_.contains(point)) {
        return {};
    }
    return {attackButton()->contains(point) ? Kind::AttackButton : Kind::Panel};
}

void PrevisionInfo::draw(sf::RenderTarget& target) const
{
    const Canvas c = canvas(registry_, target);
    const entt::entity move = AttackHelper::equippedMove(registry_, attacker_);
    const auto f = AttackHelper::forecast(registry_, attacker_, move, defender_);
    const auto& ours = registry_.get<PokemonStats>(attacker_);
    const auto& theirs = registry_.get<PokemonStats>(defender_);

    rect(c, box_.position, box_.size, sf::Color(18, 22, 34, 240), kLineColor, 2.f);
    const float left = box_.position.x + kPadding.x;
    const float right = box_.position.x + box_.size.x - kPadding.x;
    const float half = (right - left - kColumnGap) / 2.f;
    const float y1 = box_.position.y + kPadding.y;
    const float y2 = y1 + kSecondLine;

    // Ligne 1 : notre attaque | l'ennemi apres
    text(c, fitText(c.font, registry_.get<MoveInfo>(move).name, 15, kNameWidth), {left, y1}, 15);
    textRight(c, std::to_string(f.damage) + " dégâts", {left + half - kHitWidth - kActionGap, y1}, 15);
    textRight(c, std::to_string(f.hitChance) + " %", {left + half, y1}, 15);
    hpBar(c, {right - kHpLineWidth, y1}, f.defenderHpAfter, theirs.maxHp);

    separator(c, {left, y1 + kLineHeight + 4.f}, right - left);

    // Ligne 2 : nous apres | sa riposte, en miroir (un ennemi KO ne riposte pas)
    const bool counter = f.counter && f.defenderHpAfter > 0;
    hpBar(c, {left, y2}, counter ? std::max(0, ours.hp - f.counterDamage) : ours.hp, ours.maxHp);
    if (counter) {
        const float x = right - half;
        text(c, std::to_string(f.counterHitChance) + " %", {x, y2}, 15, kEnemyColor);
        text(c, std::to_string(f.counterDamage) + " dégâts", {x + kHitWidth + kActionGap, y2}, 15, kEnemyColor);
        textRight(c, fitText(c.font, registry_.get<MoveInfo>(f.counterMove).name, 15, kNameWidth), {right, y2}, 15,
                  kEnemyColor);
    } else {
        textRight(c, "Pas de riposte", {right, y2}, 15, kDimTextColor);
    }

    // Bouton : du bleu (nous) au rouge (l'ennemi)
    if (const auto button = attackButton()) {
        gradientRect(c, *button, sf::Color(40, 90, 200), sf::Color(190, 45, 50));
        rect(c, button->position, button->size, sf::Color::Transparent, sf::Color(210, 215, 235), 2.f);
        textCenter(c, "Attaquer", *button, 16);
        if (registry_.ctx().get<StageState>().debugOverlay) {
            text(c, "ou valide encore sur la cible", {button->position.x + button->size.x + 12.f, button->position.y + 6.f},
                 12, kDimTextColor);
        }
    }
}

} // namespace pe
