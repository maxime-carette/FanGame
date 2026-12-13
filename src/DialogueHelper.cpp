#include "pe/DialogueHelper.hpp"

#include "pe/DialogueRules.hpp"
#include "pe/InputLock.hpp"
#include "pe/PortraitHelper.hpp"
#include "pe/components/DialogueComponents.hpp"
#include "pe/components/StageComponents.hpp"

#include <algorithm>

namespace pe::DialogueHelper {

entt::entity current(entt::registry& registry)
{
    auto view = registry.view<DialogueLine>();
    return view.empty() ? entt::null : view.front();
}

bool isOpen(entt::registry& registry)
{
    return current(registry) != entt::null;
}

void open(entt::registry& registry, entt::entity speaker, const std::string& utf8Text,
          std::optional<Expression> expression)
{
    close(registry); // une seule replique a la fois

    DialogueLine line;
    line.speaker = speaker;
    line.text = sf::String::fromUtf8(utf8Text.begin(), utf8Text.end());

    const auto entity = registry.create();
    registry.emplace<DialogueLine>(entity, std::move(line));
    registry.emplace<StageEntity>(entity); // disparait avec le stage
    InputLock::acquire(registry, entity);  // tout le reste attend la fin de la replique

    if (expression && speaker != entt::null && registry.valid(speaker)) {
        PortraitHelper::setExpression(registry, speaker, *expression);
    }
}

bool isFullyRevealed(entt::registry& registry)
{
    const entt::entity entity = current(registry);
    if (entity == entt::null) {
        return true;
    }
    const auto& line = registry.get<DialogueLine>(entity);
    return line.revealed >= static_cast<float>(line.text.getSize());
}

void update(entt::registry& registry, float dt)
{
    for (auto [entity, line] : registry.view<DialogueLine>().each()) {
        const float total = static_cast<float>(line.text.getSize());
        line.revealed = std::min(total, line.revealed + dt * DialogueRules::kCharsPerSecond);
    }
}

void confirm(entt::registry& registry)
{
    const entt::entity entity = current(registry);
    if (entity == entt::null) {
        return;
    }
    auto& line = registry.get<DialogueLine>(entity);
    if (!isFullyRevealed(registry)) {
        line.revealed = static_cast<float>(line.text.getSize()); // 1er appui : tout le texte
        return;
    }
    close(registry); // 2e appui : on ferme
}

void close(entt::registry& registry)
{
    const entt::entity entity = current(registry);
    if (entity != entt::null) {
        registry.destroy(entity); // retire aussi son BlocksInput
    }
}

} // namespace pe::DialogueHelper
