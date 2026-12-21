#include "pe/ActionStateHelper.hpp"

#include "pe/AnimationHelper.hpp"
#include "pe/AttackHelper.hpp"
#include "pe/InputLock.hpp"
#include "pe/MovementHelper.hpp"
#include "pe/CursorHelper.hpp"
#include "pe/RangeHelper.hpp"
#include "pe/components/MapComponents.hpp"
#include "pe/components/MovementComponents.hpp"
#include "pe/components/MoveComponents.hpp"
#include "pe/components/PokemonComponents.hpp"
#include "pe/components/StageComponents.hpp"

#include <algorithm>

namespace pe::ActionStateHelper {

namespace {

bool isEnemyOf(entt::registry& registry, entt::entity pokemon, entt::entity other)
{
    return registry.all_of<Playable>(pokemon) != registry.all_of<Playable>(other);
}

// Recalcule les cases bleues/rouges du pokemon selectionne.
void refreshRanges(entt::registry& registry)
{
    const entt::entity pokemon = selected(registry);
    if (pokemon == entt::null) {
        RangeHelper::clearRanges(registry);
    } else {
        RangeHelper::showRanges(registry, pokemon);
    }
}

template <typename Tag>
entt::entity single(entt::registry& registry)
{
    auto view = registry.view<Tag>();
    return view.empty() ? entt::null : view.front();
}

} // namespace

ActionState stateOf(entt::registry& registry, entt::entity pokemon)
{
    if (!registry.valid(pokemon)) {
        return ActionState::End;
    }
    const auto* machine = registry.try_get<ActionStateMachine>(pokemon);
    return machine ? machine->state : ActionState::End;
}

// --- Questions -----------------------------------------------------------

bool canMove(entt::registry& registry, entt::entity pokemon)
{
    return stateOf(registry, pokemon) == ActionState::Idle;
}

bool canAttack(entt::registry& registry, entt::entity pokemon)
{
    if (stateOf(registry, pokemon) == ActionState::End) {
        return false;
    }
    const entt::entity move = AttackHelper::equippedMove(registry, pokemon);
    return move != entt::null && registry.get<MoveInfo>(move).pp > 0;
}

bool canAttackTarget(entt::registry& registry, entt::entity pokemon, entt::entity target)
{
    if (!canAttack(registry, pokemon) || !registry.valid(target) || !registry.all_of<PokemonInfo>(target)) {
        return false;
    }
    if (!isEnemyOf(registry, pokemon, target)) {
        return false;
    }
    return AttackHelper::inRange(registry, pokemon, AttackHelper::equippedMove(registry, pokemon), target);
}

bool canEnd(entt::registry& registry, entt::entity pokemon)
{
    return stateOf(registry, pokemon) != ActionState::End;
}

// --- Actions ---------------------------------------------------------------

bool moveTo(entt::registry& registry, entt::entity pokemon, entt::entity tile)
{
    if (!canMove(registry, pokemon) || tile == entt::null) {
        return false;
    }
    // Chemin vide = case inaccessible ou sa propre case (rester sur place n'est pas un deplacement).
    auto path = RangeHelper::pathTo(registry, pokemon, tile);
    if (path.empty()) {
        return false;
    }

    // On lance seulement la marche : la case et l etat changeront a l arrivee (finishWalk puis finishMove).
    clearTarget(registry);
    registry.remove<PathPreview>(pokemon);
    RangeHelper::clearRanges(registry);
    MovementHelper::startWalk(registry, pokemon, std::move(path));
    return true;
}

void finishMove(entt::registry& registry, entt::entity pokemon, entt::entity from)
{
    // La fin commune de la marche (case, Idle, verrou) est deja faite par MovementHelper::finishWalk.
    // Ici, seulement la regle du combat : Idle -> Moved.
    auto* machine = registry.try_get<ActionStateMachine>(pokemon);
    if (!machine) {
        return;
    }
    machine->originTile = from;
    machine->state = ActionState::Moved;
    if (selected(registry) == pokemon) {
        refreshRanges(registry); // Moved : seulement le rouge autour de sa nouvelle case
    }
}

std::optional<AttackResult> attack(entt::registry& registry, entt::entity pokemon, entt::entity target)
{
    if (!canAttackTarget(registry, pokemon, target)) {
        return std::nullopt;
    }
    const entt::entity move = AttackHelper::equippedMove(registry, pokemon);
    clearTarget(registry);
    const AttackResult result = AttackHelper::resolve(registry, pokemon, move, target);
    if (!result.attackerKo) {
        endTurn(registry, pokemon);
    } else {
        deselect(registry);
    }
    return result;
}

bool endTurn(entt::registry& registry, entt::entity pokemon)
{
    if (!canEnd(registry, pokemon)) {
        return false;
    }
    registry.get<ActionStateMachine>(pokemon).state = ActionState::End;
    registry.emplace_or_replace<HasActed>(pokemon);
    if (selected(registry) == pokemon) {
        deselect(registry);
    }
    return true;
}

bool cancelMove(entt::registry& registry, entt::entity pokemon)
{
    if (stateOf(registry, pokemon) != ActionState::Moved) {
        return false;
    }
    auto& machine = registry.get<ActionStateMachine>(pokemon);
    registry.get<PokemonInfo>(pokemon).tile = machine.originTile;
    machine.state = ActionState::Idle;
    machine.originTile = entt::null;
    clearTarget(registry);
    if (selected(registry) == pokemon) {
        registry.emplace_or_replace<PathPreview>(pokemon); // il peut de nouveau bouger
    }
    refreshRanges(registry);
    return true;
}

bool equipMove(entt::registry& registry, entt::entity pokemon, int index)
{
    if (InputLock::isLocked(registry) || !registry.valid(pokemon) || !registry.all_of<PokemonMovePool>(pokemon)) {
        return false;
    }
    auto& pool = registry.get<PokemonMovePool>(pokemon);
    if (index < 0 || index >= pool.count || registry.get<MoveInfo>(pool.moves[index]).pp <= 0) {
        return false;
    }
    pool.equipped = index;
    // La cible peut ne plus etre a portee de la nouvelle attaque.
    const entt::entity current = target(registry);
    if (current != entt::null && !canAttackTarget(registry, pokemon, current)) {
        clearTarget(registry);
    }
    if (selected(registry) == pokemon) {
        refreshRanges(registry);
    }
    return true;
}

// --- Selection / cible -------------------------------------------------------

entt::entity selected(entt::registry& registry) { return single<Selected>(registry); }
entt::entity target(entt::registry& registry) { return single<Targeted>(registry); }

void select(entt::registry& registry, entt::entity pokemon)
{
    registry.clear<Selected, PathPreview>();
    clearTarget(registry);
    registry.emplace<Selected>(pokemon);
    if (canMove(registry, pokemon)) {
        registry.emplace<PathPreview>(pokemon); // fleche vers la case bleue survolee
    }
    refreshRanges(registry);
    AnimationHelper::play(registry, pokemon, AnimId::Hop); // petit saut de reponse (non bloquant)
}

void deselect(entt::registry& registry)
{
    registry.clear<Selected, PathPreview>();
    clearTarget(registry);
    RangeHelper::clearRanges(registry);
}

void setTarget(entt::registry& registry, entt::entity pokemon)
{
    registry.clear<Targeted>();
    registry.emplace<Targeted>(pokemon);
}

void clearTarget(entt::registry& registry)
{
    registry.clear<Targeted>();
}

// --- Entrees du joueur ---------------------------------------------------------

bool inputEnabled(entt::registry& registry)
{
    const auto& state = registry.ctx().get<StageState>();
    // Regle globale : rien tant qu une entite porte BlocksInput (chute au KO, plus tard dialogues...).
    return state.phase == Phase::Player && state.outcome == Outcome::None && !InputLock::isLocked(registry);
}

void handleClick(entt::registry& registry, entt::entity tile)
{
    if (!inputEnabled(registry)) {
        return;
    }

    const entt::entity clicked = CursorHelper::pokemonOnTile(registry, tile);
    const entt::entity current = selected(registry);
    const bool clickedAvailableAlly =
        clicked != entt::null && registry.all_of<Playable>(clicked) && stateOf(registry, clicked) != ActionState::End;

    // Rien de selectionne : on selectionne un allie qui peut encore agir.
    if (current == entt::null) {
        if (clickedAvailableAlly) {
            select(registry, clicked);
        }
        return;
    }

    // Clic sur lui-meme : passer (Idle -> End ou Moved -> End).
    if (clicked == current) {
        endTurn(registry, current);
        return;
    }

    // Clic sur un ennemi attaquable : 1er clic = cible, 2e clic = attaque.
    if (clicked != entt::null && canAttackTarget(registry, current, clicked)) {
        if (registry.all_of<Targeted>(clicked)) {
            attack(registry, current, clicked);
        } else {
            setTarget(registry, clicked);
        }
        return;
    }

    // Clic sur un autre allie disponible : on change de selection (l'ancien garde son etat).
    if (clickedAvailableAlly) {
        select(registry, clicked);
        return;
    }

    // Clic sur une case bleue libre : deplacement.
    if (clicked == entt::null && tile != entt::null) {
        const auto* range = registry.try_get<TileRange>(tile);
        if (range && range->kind == TileRange::Kind::Move && moveTo(registry, current, tile)) {
            return;
        }
    }

    deselect(registry);
}

void handleCancel(entt::registry& registry)
{
    if (!inputEnabled(registry)) {
        return;
    }
    if (target(registry) != entt::null) {
        clearTarget(registry);
        return;
    }
    const entt::entity current = selected(registry);
    if (current != entt::null && cancelMove(registry, current)) {
        return;
    }
    deselect(registry);
}

void confirmAttack(entt::registry& registry)
{
    if (!inputEnabled(registry)) {
        return;
    }
    const entt::entity current = selected(registry);
    const entt::entity enemy = target(registry);
    if (current != entt::null && enemy != entt::null) {
        attack(registry, current, enemy);
    }
}

void confirmEndTurn(entt::registry& registry)
{
    const entt::entity current = selected(registry);
    if (inputEnabled(registry) && current != entt::null) {
        endTurn(registry, current);
    }
}

void confirmCancelMove(entt::registry& registry)
{
    const entt::entity current = selected(registry);
    if (inputEnabled(registry) && current != entt::null) {
        cancelMove(registry, current);
    }
}

} // namespace pe::ActionStateHelper
