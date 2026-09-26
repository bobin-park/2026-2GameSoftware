#include "../SimpleGame/ModelCache.h"
#include <cassert>

int main()
{
    tutorial::ModelCache cache;
    auto first = cache.Get(tutorial::ModelKind::BipedGiraffe);
    auto second = cache.Get(tutorial::ModelKind::BipedGiraffe);
    assert(first == second);
    assert(first->body && first->leg && first->neck && first->head);
    cache.Clear();
    auto third = cache.Get(tutorial::ModelKind::BipedGiraffe);
    assert(third != first);
    assert(first->neck); // Shared ownership preserves an outstanding immutable model.
}
