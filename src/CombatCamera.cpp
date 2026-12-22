#include "pe/CombatCamera.hpp"

#include "pe/ActionStateHelper.hpp"
#include "pe/CameraHelper.hpp"
#include "pe/CameraRules.hpp"
#include "pe/CursorHelper.hpp"
#include "pe/components/AiComponents.hpp"
#include "pe/components/MapComponents.hpp"
#include "pe/components/MovementComponents.hpp"
#include "pe/components/PokemonComponents.hpp"
#include "pe/components/StageComponents.hpp"

namespace pe::CombatCamera {

namespace {

// Un ennemi vient d'etre cible : lui et l'allie doivent etre visibles. C'est le seul moment ou la camera bouge
// pendant le tour du joueur ; une seule fois par cible, il defile ensuite comme il veut.
void showTarget(entt::registry& registry, sf::Vector2u windowSize, CombatCameraState& state)
{
    const entt::entity target = ActionStateHelper::target(registry);
    if (target == state.target) {
        return;
    }
    state.target = target;
    const entt::entity ally = ActionStateHelper::selected(registry);
    if (target == entt::null || ally == entt::null) {
        return; // cible retiree : on reste la
    }
    CameraHelper::ensureVisible(registry, windowSize, CameraHelper::areaOf(registry, {ally, target}),
                                CameraRules::kTargetSeconds);
    state.cursorFollows = CameraHelper::isMoving(registry);
}

// Pendant ce mouvement, le curseur reste sur l'ennemi : la 2e validation l'attaque, et pas la case d'a cote.
void keepCursorOnTarget(entt::registry& registry, sf::Vector2u windowSize, CombatCameraState& state)
{
    if (!state.cursorFollows) {
        return;
    }
    const entt::entity target = ActionStateHelper::target(registry);
    if (target != entt::null) {
        const entt::entity tile = registry.get<PokemonInfo>(target).tile;
        CursorHelper::moveTo(registry, windowSize,
                             CursorHelper::cellToPixel(registry, windowSize, registry.get<TileInfo>(tile).pos));
    }
    state.cursorFollows = CameraHelper::isMoving(registry); // la derniere image du mouvement compte aussi
}

// L'ennemi qui joue. L'IA attend la fin de chaque mouvement (InputLock) avant l'etape suivante.
void showEnemy(entt::registry& registry, sf::Vector2u windowSize)
{
    auto orders = registry.view<AiOrder>();
    if (orders.empty()) {
        return;
    }
    const entt::entity enemy = orders.front();
    const auto& order = registry.get<AiOrder>(enemy);
    const AiDecision& decision = order.decision;
    const sf::FloatRect area = CameraHelper::pokemonArea(registry, enemy);

    if (registry.all_of<Walking>(enemy)) {
        CameraHelper::keepInside(registry, windowSize, area); // il avance un peu a chaque image : nous aussi
    } else if (order.step == AiStep::Focus && (decision.destination != entt::null || decision.target != entt::null)) {
        CameraHelper::ensureVisible(registry, windowSize, area, CameraRules::kEnemySeconds);
    } else if (order.step == AiStep::Aim && decision.target != entt::null && registry.valid(decision.target)) {
        CameraHelper::ensureVisible(registry, windowSize,
                                    CameraHelper::join(area, CameraHelper::pokemonArea(registry, decision.target)),
                                    CameraRules::kEnemySeconds);
    }
}

} // namespace

void start(entt::registry& registry, const std::vector<std::vector<entt::entity>>& stops)
{
    const entt::entity camera = CameraHelper::camera(registry);
    registry.emplace_or_replace<CombatCameraState>(camera);

    std::vector<entt::entity> allies;
    for (auto [entity, info] : registry.view<PokemonInfo, Playable>().each()) {
        if (info.tile != entt::null) {
            allies.push_back(entity);
        }
    }

    auto& info = registry.get<CameraInfo>(camera);
    info.zoom = CameraRules::kCombatZoom;
    const sf::FloatRect first = CameraHelper::areaOf(registry, stops.empty() ? allies : stops.front());
    info.center = first.position + first.size / 2.f; // des la premiere image, sans glisser depuis le milieu

    if (stops.empty()) {
        return;
    }
    for (std::size_t i = 0; i < stops.size(); ++i) {
        CameraHelper::frame(registry, stops[i], CameraRules::kCombatZoom, i == 0 ? 0.f : CameraRules::kOpeningSeconds,
                            CameraRules::kOpeningHold);
    }
    CameraHelper::frame(registry, allies, CameraRules::kCombatZoom, CameraRules::kOpeningSeconds);
}

void update(entt::registry& registry, sf::Vector2u windowSize)
{
    const entt::entity camera = CameraHelper::camera(registry);
    if (camera == entt::null) {
        return;
    }
    auto& state = registry.get<CombatCameraState>(camera);
    keepCursorOnTarget(registry, windowSize, state);
    if (CameraHelper::isMoving(registry)) {
        return; // un mouvement est en cours : CameraHelper::update s'en occupe
    }
    const auto& info = registry.get<CameraInfo>(camera);

    if (registry.ctx().get<StageState>().phase == Phase::Player) {
        if (state.playerView) { // la phase ennemie vient de finir
            const CameraView back = *state.playerView;
            if (back.center != info.center || back.zoom != info.zoom) {
                CameraHelper::moveTo(registry, back.center, back.zoom, CameraRules::kReturnSeconds);
            }
            state.playerView.reset();
        }
        showTarget(registry, windowSize, state);
    } else {
        if (!state.playerView) { // elle vient de commencer
            state.playerView = CameraView{info.center, info.zoom};
        }
        showEnemy(registry, windowSize);
    }
}

} // namespace pe::CombatCamera
