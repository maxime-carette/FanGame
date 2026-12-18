#include "pe/ai/AiArchetypes.hpp"

#include <stdexcept>

namespace pe::AiArchetypes {

AiWeights guard()
{
    return AiWeights{}; // les valeurs par defaut
}

AiWeights brute()
{
    AiWeights w;
    w.attack = 10.f;
    w.approach = 2.f;
    w.counter = 0.3f;
    w.death = 0.f;
    w.danger = 0.f;
    return w;
}

AiWeights coward()
{
    AiWeights w;
    w.kill = 50.f;
    w.attack = 0.f;
    w.counter = 3.f;
    w.death = 60.f;
    w.danger = 2.f;
    return w;
}

AiWeights byName(const std::string& name)
{
    if (name == "guard") {
        return guard();
    }
    if (name == "brute") {
        return brute();
    }
    if (name == "coward") {
        return coward();
    }
    throw std::runtime_error("archetype d'IA inconnu '" + name + "' (guard, brute, coward)");
}

} // namespace pe::AiArchetypes
