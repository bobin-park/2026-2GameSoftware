#pragma once
#include <cstdint>
#include <memory>

namespace tutorial
{
class World;
struct Input;

class GameManager
{
public:
    static GameManager& Instance();
    GameManager(const GameManager&) = delete;
    GameManager& operator=(const GameManager&) = delete;
    ~GameManager();
    void Initialize(std::uint32_t seed = 0);
    void Update(float seconds, Input& input);
    void Shutdown();
    World& GetWorld();

private:
    GameManager();
    std::unique_ptr<World> world;
};
} // namespace tutorial
