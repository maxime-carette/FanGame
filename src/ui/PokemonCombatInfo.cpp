#include "pe/ui/PokemonCombatInfo.hpp"

#include "pe/ActionStateHelper.hpp"
#include "pe/Layout.hpp"
#include "pe/PortraitHelper.hpp"
#include "pe/components/ActionComponents.hpp"
#include "pe/components/MoveComponents.hpp"
#include "pe/components/PokemonComponents.hpp"
#include "pe/components/StageComponents.hpp"
#include "pe/ui/UiDraw.hpp"

#include <string>

namespace pe {

using namespace UiDraw;

namespace {

// --- Placement (partage entre dessin et clic) ---
constexpr float kPadding = 16.f;
constexpr float kContentWidth = Layout::kPanelWidth - 2.f * kPadding;
constexpr float kIdentityTop = 16.f;
constexpr float kHpTop = 106.f;
constexpr float kStatsTop = 134.f;
constexpr float kMovesLine = 208.f;
constexpr float kMovesTitle = 214.f;
constexpr float kMovesTop = 244.f;
constexpr float kSlotHeight = 76.f;
constexpr float kSlotGap = 8.f;
constexpr float kIconGap = 4.f;
constexpr float kButtonsGap = 14.f; // de chaque cote du separateur
constexpr float kButtonHeight = 34.f;
constexpr float kCancelWidth = 178.f;
constexpr float kDebugBottom = 48.f;

const sf::Color kPhysicalColor(240, 140, 60);
const sf::Color kSpecialColor(190, 135, 255);
const sf::Color kBrightDimColor(208, 213, 228); // petits textes de l'attaque equipee, sur fond colore

std::string rangeLabel(const MoveInfo& move)
{
    return move.rangeMin == move.rangeMax ? std::to_string(move.rangeMin)
                                          : std::to_string(move.rangeMin) + "-" + std::to_string(move.rangeMax);
}

void typeIcon(entt::registry& registry, const Canvas& c, PokemonType type, sf::Vector2f pos)
{
    const auto i = static_cast<std::size_t>(type);
    icon(c, registry.ctx().get<TypeIcons>().types[i], registry.ctx().get<TypeChart>().names[i], pos);
}

} // namespace

PokemonCombatInfo::PokemonCombatInfo(entt::registry& registry, sf::Vector2u windowSize, entt::entity pokemon)
    : registry_(registry),
      pokemon_(pokemon),
      ally_(registry.all_of<Playable>(pokemon)),
      selected_(registry.all_of<Selected>(pokemon)),
      box_({ally_ ? 0.f : Layout::rightPanelLeft(windowSize), 0.f},
           {Layout::kPanelWidth, static_cast<float>(windowSize.y)})
{
}

// --- Placement ----------------------------------------------------------------------

float PokemonCombatInfo::left() const
{
    return box_.position.x + kPadding;
}

sf::FloatRect PokemonCombatInfo::moveSlotRect(int index) const
{
    return sf::FloatRect({left(), kMovesTop + static_cast<float>(index) * (kSlotHeight + kSlotGap)},
                         {kContentWidth, kSlotHeight});
}

float PokemonCombatInfo::buttonsTop() const
{
    const auto last = moveSlotRect(registry_.get<PokemonMovePool>(pokemon_).count - 1);
    return last.position.y + last.size.y + 2.f * kButtonsGap;
}

std::optional<sf::FloatRect> PokemonCombatInfo::passButton() const
{
    if (!selected_ || !ActionStateHelper::canEnd(registry_, pokemon_)) {
        return std::nullopt;
    }
    // Toujours cale a droite : "Annuler" n'apparait jamais sous un clic destine a "Passer".
    const float shift = cancelButton() ? kCancelWidth + kSlotGap : 0.f;
    return sf::FloatRect({left() + shift, buttonsTop()}, {kContentWidth - shift, kButtonHeight});
}

std::optional<sf::FloatRect> PokemonCombatInfo::cancelButton() const
{
    if (!selected_ || ActionStateHelper::stateOf(registry_, pokemon_) != ActionState::Moved) {
        return std::nullopt;
    }
    return sf::FloatRect({left(), buttonsTop()}, {kCancelWidth, kButtonHeight});
}

Interface::Hit PokemonCombatInfo::hitTest(sf::Vector2f point) const
{
    using Kind = Interface::Hit::Kind;
    if (!selected_) {
        return {};
    }
    for (int i = 0; i < registry_.get<PokemonMovePool>(pokemon_).count; ++i) {
        if (moveSlotRect(i).contains(point)) {
            return {Kind::MoveSlot, i};
        }
    }
    if (const auto cancel = cancelButton(); cancel && cancel->contains(point)) {
        return {Kind::CancelMoveButton};
    }
    if (const auto pass = passButton(); pass && pass->contains(point)) {
        return {Kind::PassButton};
    }
    return {};
}

// --- Dessin ---------------------------------------------------------------------------

void PokemonCombatInfo::draw(sf::RenderTarget& target) const
{
    const Canvas c = canvas(registry_, target);
    rect(c, box_.position, box_.size, kPanelColor);
    const float border = ally_ ? box_.position.x + box_.size.x - 2.f : box_.position.x; // cote carte
    rect(c, {border, 0.f}, {2.f, box_.size.y}, kLineColor);

    drawIdentity(c);
    drawStats(c);
    drawMoves(c);
    drawButtons(c);
    if (registry_.ctx().get<StageState>().debugOverlay) {
        drawDebug(c);
    }
}

void PokemonCombatInfo::drawIdentity(const Canvas& c) const
{
    const auto& info = registry_.get<PokemonInfo>(pokemon_);
    const sf::Color side = ally_ ? kAllyColor : kEnemyColor;
    const sf::Vector2f pos{left(), kIdentityTop};

    // Portrait : expression courante, x2. Les ennemis regardent vers la gauche (miroir).
    rect(c, pos, {80.f, 80.f}, kBoxColor, side);
    PortraitHelper::draw(registry_, pokemon_, c.target, pos, 2.f, !ally_);

    const float x = pos.x + 96.f;
    text(c, fitText(c.font, info.name, 20, kContentWidth - 96.f), {x, pos.y}, 20);
    text(c, "Niv. " + std::to_string(info.level), {x, pos.y + 28.f}, 14, kDimTextColor);
    text(c, ally_ ? "Allié" : "Ennemi", {x + 64.f, pos.y + 28.f}, 14, side);
    if (registry_.all_of<HasActed>(pokemon_)) {
        textRight(c, "A joué", {left() + kContentWidth, pos.y + 28.f}, 14, kDimTextColor);
    }
    const auto& types = registry_.get<PokemonTypes>(pokemon_);
    for (int i = 0; i < types.count; ++i) {
        typeIcon(registry_, c, types.types[i], {x + static_cast<float>(i) * (kIconSize.x + kIconGap), pos.y + 52.f});
    }
}

void PokemonCombatInfo::drawStats(const Canvas& c) const
{
    const auto& stats = registry_.get<PokemonStats>(pokemon_);
    hpBar(c, {left(), kHpTop}, stats.hp, stats.maxHp);

    // Deux colonnes
    const auto line = [&](const std::string& label, int value, float column, float row) {
        const sf::Vector2f pos{left() + column * 140.f, kStatsTop + row * 20.f};
        text(c, label, pos, 14, kDimTextColor);
        textRight(c, std::to_string(value), {pos.x + 120.f, pos.y}, 14);
    };
    line("Attaque", stats.attack, 0.f, 0.f);
    line("Att. spé.", stats.spAttack, 1.f, 0.f);
    line("Défense", stats.defense, 0.f, 1.f);
    line("Déf. spé.", stats.spDefense, 1.f, 1.f);
    line("Vitesse", stats.speed, 0.f, 2.f);
    line("Mouvement", registry_.get<PokemonInfo>(pokemon_).movePoints, 1.f, 2.f);
}

void PokemonCombatInfo::drawMoves(const Canvas& c) const
{
    separator(c, {left(), kMovesLine}, kContentWidth);
    text(c, "Attaques", {left(), kMovesTitle}, 16);

    const auto& pool = registry_.get<PokemonMovePool>(pokemon_);
    for (int i = 0; i < pool.count; ++i) {
        const auto& move = registry_.get<MoveInfo>(pool.moves[i]);
        const sf::FloatRect box = moveSlotRect(i);
        const bool equipped = i == pool.equipped;
        const bool empty = move.pp <= 0;
        const bool physical = move.category == MoveCategory::Physical;
        const sf::Color kind = physical ? kPhysicalColor : kSpecialColor;
        const sf::Color dim = equipped ? kBrightDimColor : kDimTextColor;

        // Equipee : fond de la couleur du camp et un angle a chaque coin.
        const sf::Color equippedFill = ally_ ? sf::Color(36, 60, 108) : sf::Color(104, 36, 46);
        rect(c, box.position, box.size, equipped ? equippedFill : kBoxColor);
        rect(c, box.position, {4.f, box.size.y}, kind);
        if (equipped) {
            corners(c, sf::FloatRect(box.position - sf::Vector2f{4.f, 4.f}, box.size + sf::Vector2f{8.f, 8.f}),
                    ally_ ? sf::Color(130, 195, 255) : sf::Color(255, 140, 140));
        }

        const float x = box.position.x + 12.f;
        const float right = box.position.x + box.size.x - 8.f;
        const float y = box.position.y;
        // Ligne 1 : nom, type, categorie
        const auto& icons = registry_.ctx().get<TypeIcons>();
        const float categoryX = right - kIconSize.x;
        const float typeX = categoryX - kIconGap - kIconSize.x;
        text(c, fitText(c.font, move.name, 16, typeX - kIconGap - x), {x, y + 8.f}, 16,
             empty ? kDimTextColor : kTextColor);
        typeIcon(registry_, c, move.type, {typeX, y + 5.f});
        icon(c, physical ? icons.physical : icons.special, physical ? "Physique" : "Spéciale", {categoryX, y + 5.f});
        text(c, "Puissance " + std::to_string(move.power), {x, y + 36.f}, 13, dim);
        textRight(c, "Précision " + std::to_string(move.accuracy), {right, y + 36.f}, 13, dim);
        text(c, "PP " + std::to_string(move.pp) + " / " + std::to_string(move.maxPp), {x, y + 54.f}, 13,
             empty ? kEnemyColor : dim);
        textRight(c, "Portée " + rangeLabel(move), {right, y + 54.f}, 13, dim);
    }
}

void PokemonCombatInfo::drawButtons(const Canvas& c) const
{
    const auto pass = passButton();
    if (!pass) {
        return;
    }
    separator(c, {left(), pass->position.y - kButtonsGap}, kContentWidth);
    rect(c, pass->position, pass->size, kBoxColor, kLineColor);
    textCenter(c, "Passer", *pass, 15);
    if (const auto cancel = cancelButton()) {
        rect(c, cancel->position, cancel->size, kBoxColor, kLineColor);
        textCenter(c, "Annuler déplacement", *cancel, 15);
    }
}

void PokemonCombatInfo::drawDebug(const Canvas& c) const
{
    const float y = box_.size.y - kDebugBottom;
    if (selected_) {
        switch (ActionStateHelper::stateOf(registry_, pokemon_)) {
        case ActionState::Idle:
            text(c, "Peut se déplacer ou attaquer", {left(), y}, 13, kDimTextColor);
            break;
        case ActionState::Moved:
            text(c, "Déplacé : attaquer ou passer", {left(), y}, 13, kDimTextColor);
            break;
        case ActionState::End:
            text(c, "A fini son tour", {left(), y}, 13, kDimTextColor);
            break;
        }
    }
    tileLine(c, registry_, registry_.get<PokemonInfo>(pokemon_).tile, {left(), y + 18.f}, kContentWidth);
}

} // namespace pe
