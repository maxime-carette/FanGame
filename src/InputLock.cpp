#include "pe/InputLock.hpp"

#include "pe/components/StageComponents.hpp"

namespace pe::InputLock {

void acquire(entt::registry& registry, entt::entity entity)
{
    if (!registry.valid(entity)) {
        return;
    }
    ++registry.get_or_emplace<BlocksInput>(entity).count;
}

void release(entt::registry& registry, entt::entity entity)
{
    if (!registry.valid(entity)) {
        return;
    }
    auto* lock = registry.try_get<BlocksInput>(entity);
    if (!lock) {
        return;
    }
    if (--lock->count <= 0) {
        registry.remove<BlocksInput>(entity);
    }
}

bool isLocked(entt::registry& registry)
{
    return !registry.view<BlocksInput>().empty();
}

} // namespace pe::InputLock
