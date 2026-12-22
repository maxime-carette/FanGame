#include "pe/CombatCamera.hpp"

#include "pe/ActionStateHelper.hpp"
#include "pe/CameraHelper.hpp"
#include "pe/CameraRules.hpp"
#include "pe/MovementRules.hpp"
#include "pe/components/AiComponents.hpp"
#include "pe/components/MoveComponents.hpp"
#include "pe/components/MovementComponents.hpp"
#include "pe/components/PokemonComponents.hpp"
#include "pe/components/StageComponents.hpp"

#include <algorithm>

namespace pe::CombatCamera {

namespace {

// La plus grande portee de ses attaques : changer d'attaque ne doit pas demander un autre mouvement.
int maxRange(entt::registry& registry, entt::entity pokemon)
{
    int range = 0;
    const auto& pool = registry.get<PokemonMovePool>(pokemon);
    for (int i = 0; i < pool.count; ++i) {
        range = std::max(range, registry.get<MoveInfo>(pool.moves[i]).rangeMax);
    }
    return range;
}

// L'allie selectionne et tout ce qu'il peut toucher. Une seule fois par (pokemon, case) : ensuite, le
// joueur defile comme il veut. Annuler un deplacement change la case, donc la regle s'applique seule.
void showSelected(entt::registry& registry, sf::Vector2u windowSize, CombatCameraState& state)
{
    const entt::entity ally = ActionStateHelper::selected(registry);
    if (ally == entt::null) {
        state.pokemon = state.tile = entt::null;
        return;
    }
    // En marche : la case d'arrivee. Sinon : sa case.
    const auto* walking = registry.try_get<Walking>(ally);
    const entt::entity tile = walking ? walking->path.back() : registry.get<PokemonInfo>(ally).tile;
    if (ally == state.pokemon && tile == state.tile) {
        return;
    }
    state.pokemon = ally;
    state.tile = tile;
    // Pendant une marche, la camera arrive en meme temps que lui.
    const float walk = walking ? static_cast<float>(walking->path.size()) / MovementRules::kWalkTilesPerSecond : 0.f;
    CameraHelper::ensureVisible(registry, windowSize, CameraHelper::tileArea(registry, tile, maxRange(registry, ally)),
                                std::max(CameraRules::kSelectSeconds, walk));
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
    if (camera == entt::null || CameraHelper::isMoving(registry)) {
        return; // un mouvement est en cours : CameraHelper::update s'en occupe
    }
    auto& state = registry.get<CombatCameraState>(camera);
    const auto& info = registry.get<CameraInfo>(camera);

    if (registry.ctx().get<StageState>().phase == Phase::Player) {
        if (state.playerView) { // la phase ennemie vient de finir
            const CameraView back = *state.playerView;
            if (back.center != info.center || back.zoom != info.zoom) {
                CameraHelper::moveTo(registry, back.center, back.zoom, CameraRules::kReturnSeconds);
            }
            state.playerView.reset();
        }
        showSelected(registry, windowSize, state);
    } else {
        if (!state.playerView) { // elle vient de commencer
            state.playerView = CameraView{info.center, info.zoom};
        }
        showEnemy(registry, windowSize);
    }
}

} // namespace pe::CombatCamera
