#include "pe/ui/StageTitle.hpp"

#include "pe/Layout.hpp"
#include "pe/components/StageComponents.hpp"
#include "pe/ui/UiDraw.hpp"

#include <string>

namespace pe {

namespace {
constexpr sf::Vector2f kSize{264.f, Layout::kTitleHeight};
constexpr float kTop = Layout::kMapUiMargin;
} // namespace

StageTitle::StageTitle(entt::registry& registry, sf::Vector2u windowSize)
    : registry_(registry), box_({(static_cast<float>(windowSize.x) - kSize.x) / 2.f, kTop}, kSize)
{
}

void StageTitle::draw(sf::RenderTarget& target) const
{
    const auto c = UiDraw::canvas(registry_, target);
    const auto& state = registry_.ctx().get<StageState>();
    const bool player = state.phase == Phase::Player;

    UiDraw::rect(c, box_.position, box_.size, player ? sf::Color(30, 60, 130, 225) : sf::Color(120, 30, 40, 225),
                 player ? sf::Color(150, 200, 255, 150) : sf::Color(255, 160, 160, 150));
    UiDraw::textCenter(c, "Tour " + std::to_string(state.turn) + (player ? " - Phase joueur" : " - Phase ennemie"),
                       box_, 20);
}

} // namespace pe
