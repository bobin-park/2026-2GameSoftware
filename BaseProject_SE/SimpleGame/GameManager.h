#pragma once
#include <cstdint>
#include <memory>
#include <string>

namespace tutorial
{
class World;
struct Input;

struct SaveOperation
{
    std::uint64_t timestampMs = 0;
    std::string result;
};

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
    bool Save(std::string& error, const std::wstring& path = L"");
    bool Load(std::string& error, const std::wstring& path = L"");
    const SaveOperation& LastSave() const { return lastSave; }
    const SaveOperation& LastLoad() const { return lastLoad; }

private:
    GameManager();
    std::unique_ptr<World> world;
    SaveOperation lastSave;
    SaveOperation lastLoad;
#ifndef NDEBUG
    int debugClockStage = -1;
#endif
};
} // namespace tutorial
