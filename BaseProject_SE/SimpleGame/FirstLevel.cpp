#include "stdafx.h"
#include "FirstLevel.h"
#include "Profiler.h"
#include <algorithm>
#include <queue>
#include <random>

namespace tutorial
{
constexpr float FirstLevel::CellSize;
constexpr float FirstLevel::HalfSize;

int PlayerStats::MaxHealth() const
{
    return 100 + (level - 1) * 12;
}

int PlayerStats::Attack() const
{
    return 14 + (level - 1) * 4 + charms * 2;
}

int PlayerStats::Defense() const
{
    return 2 + level - 1;
}

int PlayerStats::RequiredExperience() const
{
    return level < 30 ? 60 + (level - 1) * 40 : 0;
}

bool PlayerStats::AddExperience(int amount)
{
    totalExperience = std::min(100000000, totalExperience + amount);
    if (level >= 30)
        return false;

    experience += amount;
    bool leveledUp = false;
    while (level < 30 && experience >= RequiredExperience())
    {
        experience -= RequiredExperience();
        ++level;
        health = MaxHealth();
        leveledUp = true;
    }

    if (level == 30)
        experience = 0;

    return leveledUp;
}

FirstLevel::FirstLevel(std::uint32_t initialSeed) : seed(initialSeed)
{
    Generate(seed);
}

Vec3 FirstLevel::CellCenter(int index) const
{
    return {-HalfSize + (index % Side + .5f) * CellSize, 0, -HalfSize + (index / Side + .5f) * CellSize};
}

int FirstLevel::CellIndex(Vec3 position) const
{
    int x = int(std::floor((position.x + HalfSize) / CellSize));
    int z = int(std::floor((position.z + HalfSize) / CellSize));
    if (x < 0 || x >= Side || z < 0 || z >= Side)
        return -1;

    return z * Side + x;
}

bool FirstLevel::Connected() const
{
    const int start = CellCount / 2;
    if (cells[start] != 0)
        return false;

    std::array<bool, CellCount> visited{};
    std::queue<int> open;
    open.push(start);
    visited[start] = true;
    while (!open.empty())
    {
        int at = open.front();
        open.pop();
        for (int next : {at - 1, at + 1, at - Side, at + Side})
        {
            if (next < 0 || next >= CellCount || std::abs(at % Side - next % Side) > 1)
                continue;
            if (cells[next] != 0 || visited[next])
                continue;

            visited[next] = true;
            open.push(next);
        }
    }

    for (int i = 0; i < CellCount; ++i)
    {
        if (cells[i] == 0 && !visited[i])
            return false;
    }

    return true;
}

bool FirstLevel::CanWalk(Vec3 p) const
{
    if (collisionScene)
        return std::abs(p.x) < HalfSize - .4f && std::abs(p.z) < HalfSize - .4f && !collisionScene->Blocks(p);
    constexpr float radius = .4f;
    int index = CellIndex(p);
    if (index < 0 || cells[index] != 0)
        return false;

    // Account for body radius, not just the cell under the actor's center.
    for (int z = index / Side - 1; z <= index / Side + 1; ++z)
    {
        for (int x = index % Side - 1; x <= index % Side + 1; ++x)
        {
            if (x < 0 || x >= Side || z < 0 || z >= Side)
                return false;
            if (cells[z * Side + x] == 0)
                continue;

            const Vec3 center = CellCenter(z * Side + x);
            const float dx = std::max(0.f, std::abs(p.x - center.x) - CellSize * .5f);
            const float dz = std::max(0.f, std::abs(p.z - center.z) - CellSize * .5f);
            if (dx * dx + dz * dz < radius * radius)
                return false;
        }
    }

    return true;
}

bool FirstLevel::ClearSegment(Vec3 from, Vec3 to) const
{
    int steps = std::max(1, int(std::ceil(Distance(from, to) / .2f)));
    for (int step = 0; step <= steps; ++step)
    {
        if (!CanWalk(from + (to - from) * (float(step) / steps)))
            return false;
    }

    return true;
}

void FirstLevel::Generate(std::uint32_t newSeed)
{
    CpuScope scope(CpuMetric::WorldGenerate);
    collisionScene = nullptr;
    seed = newSeed;
    std::mt19937 random(seed);
    cells.fill(0);
    for (int i = 0; i < CellCount; ++i)
    {
        if (i % Side == 0 || i % Side == Side - 1 || i / Side == 0 || i / Side == Side - 1)
            cells[i] = 1;
    }

    houses.clear();
    for (Vec3 center : {Vec3{-12, 0, -8},
                        Vec3{12, 0, -8},
                        Vec3{-12, 0, 8},
                        Vec3{12, 0, 8},
                        Vec3{-4, 0, 16},
                        Vec3{8, 0, 16}})
    {
        houses.push_back({center, 3.8f, 3.8f, 3.2f, {.65f, .38f, .26f}});
        cells[CellIndex(center)] = 3;
    }

    // The village and the optional mission clearing are authored safe spaces.
    for (int attempt = 0; attempt < 110; ++attempt)
    {
        int cell = int(random() % CellCount);
        Vec3 center = CellCenter(cell);
        bool missionClearing = center.x <= -24 && center.x >= -36 && center.z <= -20 && center.z >= -36;
        if (cells[cell] != 0 || Distance(center, {}) < 24.f || missionClearing)
            continue;

        cells[cell] = random() % 4 == 0 ? 2 : 1;
        if (!Connected())
            cells[cell] = 0;
    }

    std::vector<int> candidates;
    for (int i = 0; i < CellCount; ++i)
    {
        float distance = Distance(CellCenter(i), {});
        if (cells[i] == 0 && distance >= 24 && distance <= 40)
            candidates.push_back(i);
    }
    std::shuffle(candidates.begin(), candidates.end(), random);
    for (size_t i = 0; i < herbSites.size(); ++i)
        herbSites[i] = CellCenter(candidates[i]);

    enemies.clear();
    loot.clear();
    herbsCollected.fill(false);
    errandActive = false;
    guardActive = false;
}

void FirstLevel::Enter(World& world)
{
    world.player = world.camera = {};
    world.paused = world.journal = world.moving = world.running = false;
    world.movementPhase = world.time = world.elapsed = world.yaw = 0;
    world.dialogue.clear();
    world.speaker.clear();
    ++world.sceneRevision;
    attackCooldown = attackVisual = hurtVisual = deathTimer = 0;
    invulnerability = 2.f;
    stats.health = stats.MaxHealth();
    residents = world.residents;
    std::vector<Vec3> homes;
    for (int i = 0; i < CellCount; ++i)
    {
        Vec3 p = CellCenter(i);
        if (CanWalk(p) && Distance(p, {}) >= 8 && Distance(p, {}) <= 20)
            homes.push_back(p);
    }
    for (size_t i = 0; i < residents.size(); ++i)
    {
        residents[i].home = i == 0 ? Vec3{0, 0, 4} : homes[(i - 1) % homes.size()];
        residents[i].position = residents[i].home;
        residents[i].wander = i != 0;
    }

    Notify("마을에 오신 것을 환영해요. 광장의 피프와 E로 이야기해 보세요.");
}

Vec3 FirstLevel::GuidePosition() const
{
    return residents.empty() ? Vec3{0, 0, 4} : residents.front().position;
}

void FirstLevel::UseScene(const SceneGraph* graph)
{
    collisionScene = graph;
}

bool FirstLevel::GuardCleared() const
{
    return guardActive && !enemies.empty() &&
           std::all_of(enemies.begin(),
                       enemies.end(),
                       [](const LevelEnemy& enemy)
                       {
                           return enemy.health <= 0;
                       });
}

std::string FirstLevel::Objective() const
{
    if (GuardCleared())
        return "피프에게 숲길 의뢰 완료 보고하기 [E]";
    if (errandActive)
    {
        int count = int(std::count(herbsCollected.begin(), herbsCollected.end(), true));
        return count == 3 ? "약초를 모았어요! 피프에게 전달하기 [E]"
                          : "이웃을 위한 약초 모으기 [E] " + std::to_string(count) + "/3";
    }
    if (guardActive)
        return "선택 의뢰: 북서쪽 숲길의 침입자 두 명 정리";
    return "광장의 피프에게 생활 의뢰 받기 [E]";
}

void FirstLevel::UpdateResidents(World& world)
{
    CpuScope scope(CpuMetric::Residents);
    float time = world.time;
    for (size_t i = 1; i < residents.size(); ++i)
    {
        if (!world.ActorActive("resident/" + std::to_string(i)))
            continue;
        auto& resident = residents[i];
        Vec3 next = resident.home +
                    Vec3{std::sin(time * .35f + float(i)) * .6f, 0, std::cos(time * .35f + float(i)) * .5f};
        if (ClearSegment(resident.position, next))
            resident.position = next;
    }
}

void FirstLevel::Interact(World& world)
{
    CpuScope scope(CpuMetric::Interaction);
    if (errandActive)
    {
        for (size_t i = 0; i < herbSites.size(); ++i)
        {
            if (world.ActorActive("herb/" + std::to_string(i)) && !herbsCollected[i] &&
                Distance(world.player, herbSites[i]) < 2.5f && ClearSegment(world.player, herbSites[i]))
            {
                herbsCollected[i] = true;
                Notify("약초를 모았어요. 세 곳에서 모아 피프에게 전달해 주세요.");
                return;
            }
        }
    }

    if (world.ActorActive("resident/0") && Distance(world.player, GuidePosition()) < 2.8f &&
        ClearSegment(world.player, GuidePosition()))
    {
        if (GuardCleared())
        {
            guardActive = false;
            guardCompleted = true;
            enemies.clear();
            stats.AddExperience(80);
            stats.gold = std::min(1000000, stats.gold + 12);
            Notify("피프: 숲길이 안전해졌어. 고마워! 경험치 +80 / 금화 +12");
        }
        else if (!errandActive)
        {
            errandActive = true;
            herbsCollected.fill(false);
            Notify("피프: 이웃의 차에 쓸 약초를 세 곳에서 모아 줄래? 노란 점을 따라가 봐.");
        }
        else if (std::all_of(herbsCollected.begin(),
                             herbsCollected.end(),
                             [](bool value)
                             {
                                 return value;
                             }))
        {
            errandActive = false;
            ++errandsCompleted;
            bool leveledUp = stats.AddExperience(80);
            stats.gold = std::min(1000000, stats.gold + 6);
            stats.potions = std::min(99, stats.potions + 1);
            if (errandsCompleted % 3 == 0)
                stats.charms = std::min(5, stats.charms + 1);
            Notify(leveledUp ? "피프: 고마워! 경험치 +80 / 레벨 상승! 능력치도 올랐어."
                             : "피프: 고마워! 경험치 +80 / 금화 +6 / 회복약 +1");
        }
        else
        {
            Notify("피프: 약초 세 곳을 모두 확인해 줘. 전투 없이도 충분히 성장할 수 있어.");
        }
        return;
    }

    size_t residentIndex = 0;
    for (const auto& resident : residents)
    {
        if (!world.ActorActive("resident/" + std::to_string(residentIndex++)))
            continue;
        if (Distance(world.player, resident.position) < 2.5f && ClearSegment(world.player, resident.position))
        {
            Notify(std::string(resident.name) + ": " + resident.line);
            return;
        }
    }
    Notify("주민에게 다가가 E로 대화하거나 노란 약초 표식을 찾아보세요.");
}

void FirstLevel::AcceptGuardMission(World& world)
{
    if (!world.ActorActive("resident/0") || Distance(world.player, GuidePosition()) >= 2.8f)
        return;
    if (errandsCompleted < 3 || guardActive || guardCompleted)
    {
        Notify(guardCompleted ? "피프: 숲길은 이제 안전해. 평소의 마을 생활을 즐겨 줘."
               : guardActive  ? "피프: 수락한 숲길 의뢰를 마치면 돌아와 줘."
                              : "피프: 생활 의뢰 세 번을 마치면 선택 숲길 의뢰를 부탁할게.");
        return;
    }

    guardActive = true;
    enemies.clear();
    for (Vec3 position : {Vec3{-32, 0, -24}, Vec3{-32, 0, -32}})
    {
        LevelEnemy enemy;
        enemy.actor.home = enemy.actor.position = enemy.nextWaypoint = position;
        enemy.actor.speed = 2.1f;
        enemy.level = stats.level;
        enemy.health = enemy.maxHealth = 32 + (enemy.level - 1) * 6;
        enemies.push_back(enemy);
    }
    Notify("선택 의뢰 수락: 북서쪽 숲길의 침입자 두 명을 정리하고 피프에게 돌아오세요.");
}

void FirstLevel::Notify(const std::string& message)
{
    notice = message;
    noticeTimer = 4.f;
}

Vec3 FirstLevel::NextStep(Vec3 from, Vec3 to) const
{
    CpuScope scope(CpuMetric::Navigation);
    int start = CellIndex(from), end = CellIndex(to);
    if (start < 0 || end < 0 || !CanWalk(from) || !CanWalk(to))
        return from;
    if (start == end)
        return to;

    std::array<int, CellCount> previous;
    previous.fill(-1);
    std::queue<int> open;
    open.push(start);
    previous[start] = start;
    while (!open.empty() && previous[end] < 0)
    {
        Profiler::Add(PerfCounter::NavigationNodes);
        int at = open.front();
        open.pop();
        for (int next : {at - 1, at + 1, at - Side, at + Side})
        {
            if (next < 0 || next >= CellCount || std::abs(at % Side - next % Side) > 1)
                continue;
            if (previous[next] >= 0 || !CanWalk(CellCenter(next)))
                continue;

            previous[next] = at;
            open.push(next);
        }
    }

    if (previous[end] < 0)
        return from;

    int next = end;
    while (previous[next] != start)
        next = previous[next];

    Vec3 waypoint = CellCenter(next);
    // Off-center actors first recenter if a diagonal shortcut clips a wall.
    return ClearSegment(from, waypoint) ? waypoint : CellCenter(start);
}

void FirstLevel::MovePlayer(World& world, const Input& input, float dt)
{
    float right = float(input.down['d']) - float(input.down['a']);
    float forward = float(input.down['w']) - float(input.down['s']);
    Vec3 direction{(right - forward) * .70710678f, 0, (-right - forward) * .70710678f};
    float length = Distance(direction, {});
    if (length < .001f)
        return;

    const Vec3 before = world.player;
    float speed = input.sprintHeld ? world.movement.runSpeed : world.movement.walkSpeed;
    Vec3 step = direction * (speed * dt / length);
    world.yaw = std::atan2(direction.x, direction.z);
    Vec3 next = world.player;
    next.x += step.x;
    if (ClearSegment(world.player, next))
        world.player = next;
    next = world.player;
    next.z += step.z;
    if (ClearSegment(world.player, next))
        world.player = next;

    float traveled = Distance(before, world.player);
    world.moving = traveled > .0001f;
    world.running = world.moving && input.sprintHeld;
    world.movementPhase += traveled * 3.16f;
}

void FirstLevel::Attack(World& world)
{
    CpuScope scope(CpuMetric::Combat);
    if (!guardActive)
        return;

    attackCooldown = .45f;
    attackVisual = .18f;
    Vec3 forward{std::sin(world.yaw), 0, std::cos(world.yaw)};

    size_t enemyIndex = 0;
    for (auto& enemy : enemies)
    {
        if (!world.ActorActive("monster/" + std::to_string(enemyIndex++)))
            continue;
        if (enemy.health <= 0)
            continue;

        Vec3 delta = enemy.actor.position - world.player;
        float distance = Distance(enemy.actor.position, world.player);
        if (distance > 2.8f ||
            (distance > .1f && (delta.x * forward.x + delta.z * forward.z) / distance < .15f))
            continue;
        if (!ClearSegment(world.player, enemy.actor.position))
            continue;

        int damage = std::max(1, stats.Attack() - enemy.level);
        enemy.health = std::max(0, enemy.health - damage);
        enemy.hitFlash = .16f;
        Notify("적에게 " + std::to_string(damage) + " 피해");
        if (enemy.health != 0)
            continue;

        ++stats.kills;
        int gained = 25 + (enemy.level - 1) * 5;
        bool leveledUp = stats.AddExperience(gained);
        LootBag bag;
        bag.instance = nextLootInstance++;
        bag.position = enemy.actor.position;
        bag.gold = 3 + enemy.level;
        bag.charms = stats.kills % 3 == 0 ? 1 : 0;
        loot.push_back(bag);
        Notify(leveledUp ? "레벨 상승! 최대 체력·공격력·방어력이 증가했습니다."
                         : "처치! 경험치 +" + std::to_string(gained) + " / E로 전리품 줍기");
    }
}

void FirstLevel::UpdateEnemies(World& world, float dt)
{
    CpuScope scope(CpuMetric::Enemies);
    if (!guardActive)
        return;

    size_t enemyIndex = 0;
    for (auto& enemy : enemies)
    {
        if (!world.ActorActive("monster/" + std::to_string(enemyIndex++)))
            continue;
        enemy.hitFlash = std::max(0.f, enemy.hitFlash - dt);
        enemy.attackCooldown = std::max(0.f, enemy.attackCooldown - dt);
        if (enemy.health <= 0)
        {
            continue;
        }

        float distance = Distance(world.player, enemy.actor.position);
        bool chase = distance < 15.f && Distance(world.player, {}) > 24.f;
        Vec3 goal = chase ? world.player : enemy.actor.home;
        enemy.routeTimer -= dt;
        if (enemy.routeTimer <= 0 || Distance(enemy.actor.position, enemy.nextWaypoint) < .12f)
        {
            enemy.nextWaypoint = NextStep(enemy.actor.position, goal);
            enemy.routeTimer = .4f;
        }

        if ((!chase || distance > 1.5f) && Distance(goal, enemy.actor.position) > .15f)
        {
            Vec3 direction = enemy.nextWaypoint - enemy.actor.position;
            float length = Distance(direction, {});
            if (length > .001f)
            {
                Vec3 next =
                    enemy.actor.position + direction * (std::min(length, enemy.actor.speed * dt) / length);
                if (Distance(next, {}) > 24.f && ClearSegment(enemy.actor.position, next))
                {
                    enemy.actor.animationPhase += Distance(next, enemy.actor.position) * 4.f;
                    enemy.actor.position = next;
                    enemy.actor.yaw = std::atan2(direction.x, direction.z);
                }
            }
        }

        if (chase && distance < 1.9f && enemy.attackCooldown <= 0 && invulnerability <= 0 &&
            ClearSegment(enemy.actor.position, world.player))
        {
            stats.health = std::max(0, stats.health - std::max(1, 8 + enemy.level * 2 - stats.Defense()));
            enemy.attackCooldown = 1.2f;
            invulnerability = .55f;
            hurtVisual = .25f;
            if (stats.health == 0)
            {
                deathTimer = 2.f;
                Notify("쓰러졌습니다. 경험치는 유지하고 마을에서 회복합니다.");
                break;
            }
        }
    }
}

void FirstLevel::Update(World& world, Input& input, float dt)
{
    world.moving = world.running = false;
    if (input.pressed[27])
    {
        world.paused = !world.paused;
        input.Consume();
        return;
    }

    if (world.paused)
    {
        if (input.pressed['t'])
            leaveRequested = true;
        if (input.pressed['r'] || input.pressed['n'])
        {
            bool restart = input.pressed['r'];
            if (restart)
            {
                stats = PlayerStats{};
                errandsCompleted = 0;
                guardCompleted = false;
            }
            Generate(restart ? seed : seed + 1u);
            Enter(world);
            input.Clear();
        }
        input.Consume();
        return;
    }

    world.time += dt;
    world.elapsed += dt;
    if (input.pressed['\t'])
        world.journal = !world.journal;
    attackCooldown = std::max(0.f, attackCooldown - dt);
    attackVisual = std::max(0.f, attackVisual - dt);
    hurtVisual = std::max(0.f, hurtVisual - dt);
    invulnerability = std::max(0.f, invulnerability - dt);
    noticeTimer = std::max(0.f, noticeTimer - dt);
    for (auto& bag : loot)
        bag.remainingTime -= dt;
    loot.erase(std::remove_if(loot.begin(),
                              loot.end(),
                              [](const LootBag& bag)
                              {
                                  return bag.remainingTime <= 0;
                              }),
               loot.end());

    if (deathTimer > 0)
    {
        deathTimer -= dt;
        if (deathTimer <= 0)
        {
            world.player = world.camera = {};
            stats.health = stats.MaxHealth();
            invulnerability = 3.f;
        }
        input.Consume();
        return;
    }

    MovePlayer(world, input, dt);
    UpdateResidents(world);
    if (input.pressed['f'])
        AcceptGuardMission(world);

    if ((input.down[' '] || input.down['j']) && attackCooldown <= 0)
        Attack(world);

    if (input.pressed['e'])
    {
        bool pickedUp = false;
        for (auto& bag : loot)
        {
            if (!world.ActorActive("loot/" + std::to_string(bag.instance)) ||
                Distance(world.player, bag.position) > 2.5f || !ClearSegment(world.player, bag.position))
                continue;
            stats.gold = std::min(1000000, stats.gold + bag.gold);
            stats.potions = std::min(99, stats.potions + bag.potions);
            stats.charms = std::min(5, stats.charms + bag.charms);
            bag.remainingTime = 0;
            pickedUp = true;
        }
        if (pickedUp)
            Notify("전리품 획득! 부적은 자동 적용됩니다. Tab으로 확인하세요.");
        else
            Interact(world);
        loot.erase(std::remove_if(loot.begin(),
                                  loot.end(),
                                  [](const LootBag& bag)
                                  {
                                      return bag.remainingTime <= 0;
                                  }),
                   loot.end());
    }

    if (input.pressed['q'] && stats.potions > 0 && stats.health < stats.MaxHealth())
    {
        --stats.potions;
        stats.health = std::min(stats.MaxHealth(), stats.health + 45);
        Notify("회복약 사용: 체력 +45");
    }

    UpdateEnemies(world, dt);
    world.camera = world.camera + (world.player - world.camera) * (1 - std::exp(-5.f * dt));
    input.Consume();
}
} // namespace tutorial
