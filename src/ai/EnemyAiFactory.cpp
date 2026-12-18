#include "pe/ai/EnemyAiFactory.hpp"

#include "pe/ai/Stage01Ai.hpp"

#include <stdexcept>

namespace pe::EnemyAiFactory {

std::unique_ptr<EnemyAi> create(const std::string& name)
{
    // Un nouveau niveau avec sa propre IA : sa classe, et une ligne ici.
    if (name.empty()) {
        return std::make_unique<IdleAi>();
    }
    if (name == "stage01") {
        return std::make_unique<Stage01Ai>();
    }
    throw std::runtime_error("IA de niveau inconnue '" + name + "' (stage01)");
}

} // namespace pe::EnemyAiFactory
