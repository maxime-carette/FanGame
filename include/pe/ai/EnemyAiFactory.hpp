#pragma once

#include "pe/ai/EnemyAi.hpp"

#include <memory>
#include <string>

namespace pe::EnemyAiFactory {

// Le champ "ai" de map.json -> la classe d'IA du niveau.
// Nom vide (pas de "ai") : IdleAi. Nom inconnu : exception avec la liste des noms connus.
std::unique_ptr<EnemyAi> create(const std::string& name);

} // namespace pe::EnemyAiFactory
