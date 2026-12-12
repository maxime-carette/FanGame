#include "pe/InputLock.hpp"

#include "pe/components/StageComponents.hpp"

namespace pe::InputLock {

bool isLocked(entt::registry& registry)
{
    return !registry.view<BlocksInput>().empty();
}

} // namespace pe::InputLock
