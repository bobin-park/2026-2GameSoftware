#include "stdafx.h"
#include "TutorialWorld.h"
#include "Profiler.h"
#include "FirstLevel.h"
#include <chrono>
#include <algorithm>
#include <cctype>
#include <queue>

namespace tutorial
{
void Input::Key(unsigned char key, bool value)
{
    key = static_cast<unsigned char>(std::tolower(key));
    if (value && !down[key])
        pressed[key] = true;
    down[key] = value;
}

void Input::Clear()
{
    sprintHeld = false;
    moveClicked = pointerValid = false;
    clickUIX = clickUIY = -1;
    pointerCancelled = true;

    for (int i = 0; i < 256; ++i)
        down[i] = pressed[i] = false;
}

void Input::Consume()
{
    moveClicked = pointerCancelled = false;
    for (bool& p : pressed)
        p = false;
}

World::World()
{
    houses = {{{-12, 0, 7}, 6, 5, 4, {.67f, .29f, .22f}},
              {{-11, 0, -5}, 6, 5, 3.8f, {.24f, .43f, .43f}},
              {{10, 0, 9}, 6, 5, 3.3f, {.78f, .46f, .24f}},
              {{10, 0, -3}, 5, 5, 4, {.43f, .38f, .58f}},
              {{-9, 0, 20}, 4, 4, 2.7f, {.43f, .55f, .33f}}};
    houses.push_back({{-35, 0, 0}, 5, 5, 3.4f, {.45f, .55f, .35f}});
    houses.push_back({{-46, 0, 24}, 6, 5, 4, {.7f, .4f, .28f}});
    houses.push_back({{23, 0, 26}, 5, 4, 3, {.4f, .5f, .6f}});
    houses.push_back({{38, 0, -66}, 7, 5, 4, {.65f, .42f, .3f}});
    houses.push_back({{-68, 0, -54}, 5, 4, 3.2f, {.4f, .55f, .35f}});
    for (const auto& h : houses)
        obstacles.push_back({h.position, h.width * .5f + .3f, h.depth * .5f + .3f, false});
    residents = {{"피프 / 마을 안내원",
                  "가시울 마을에 온 걸 환영해! 누구에게나 자기 자리가 있지.",
                  {0, 0, 12},
                  {},
                  .85f,
                  0,
                  {.8f, .66f, .46f},
                  {.25f, .57f, .58f},
                  false},
                 {"브루노 / 등불 장인",
                  "작은 정성이 온 마을을 환하게 만들 수 있어.",
                  {-4, 0, 1},
                  {},
                  1.35f,
                  1,
                  {.39f, .25f, .18f},
                  {.79f, .43f, .24f},
                  false},
                 {"펀 / 정원사",
                  "해 질 무렵 허브 향기가 가장 좋아.",
                  {-7, 0, 12},
                  {},
                  .72f,
                  0,
                  {.88f, .83f, .7f},
                  {.47f, .58f, .31f},
                  true},
                 {"로완 / 제빵사",
                  "따뜻한 산딸기 빵이야! 피프 몫도 남겨 뒀어.",
                  {5, 0, 8},
                  {},
                  1,
                  2,
                  {.78f, .4f, .19f},
                  {.86f, .73f, .47f},
                  true},
                 {"모스 / 목수",
                  "작은 문도 큰 문도 필요하지. 집은 모두에게 편해야 해.",
                  {-6, 0, -6},
                  {},
                  1.45f,
                  1,
                  {.5f, .39f, .27f},
                  {.3f, .47f, .55f},
                  true},
                 {"틸리 / 우편 배달부",
                  "호숫가 지름길을 좋아해. 반짝이는 물결도 구경해 봐!",
                  {6, 0, 3},
                  {},
                  .6f,
                  3,
                  {.56f, .58f, .62f},
                  {.79f, .43f, .49f},
                  true},
                 {"헤이즐 / 꽃집 주인",
                  "고마운 마음은 꽃 한 송이로 전해 봐.",
                  {-5, 0, 7},
                  {},
                  .85f,
                  2,
                  {.69f, .4f, .24f},
                  {.57f, .4f, .64f},
                  true},
                 {"오토 / 낚시꾼",
                  "서쪽 물가의 밝은 돌이 햇빛을 머금고 있어.",
                  {18, 0, -8},
                  {},
                  1.05f,
                  1,
                  {.45f, .32f, .23f},
                  {.37f, .57f, .57f},
                  false},
                 {"렌 / 독서가",
                  "숲의 수지가 호박빛으로 빛나. 작은 등을 따라가 봐.",
                  {-17, 0, -17},
                  {},
                  .7f,
                  3,
                  {.68f, .67f, .59f},
                  {.73f, .5f, .29f},
                  false},
                 {"주니퍼 / 이웃",
                  "저녁에 환영 등불 앞에서 만나자.",
                  {3, 0, -5},
                  {},
                  1.1f,
                  0,
                  {.72f, .67f, .55f},
                  {.49f, .57f, .7f},
                  true},
                 {"다래 / 양봉가",
                  "꽃이 많아지면 벌들도 더 즐거워하지.",
                  {-35, 0, 5},
                  {},
                  0.7f,
                  0,
                  {.65f, .48f, .32f},
                  {.4f, .55f, .6f},
                  true},
                 {"솔 / 숲지기",
                  "숲길에서는 어린 나무를 조심해 줘.",
                  {-58, 0, -25},
                  {},
                  1.2f,
                  1,
                  {.65f, .48f, .32f},
                  {.4f, .55f, .6f},
                  true},
                 {"보리 / 농부",
                  "오늘 수확한 채소는 이웃과 나눌 거야.",
                  {-47, 0, 30},
                  {},
                  0.9f,
                  2,
                  {.65f, .48f, .32f},
                  {.4f, .55f, .6f},
                  true},
                 {"루리 / 도예가",
                  "작은 찻잔부터 큰 그릇까지 빚고 있어.",
                  {-29, 0, 31},
                  {},
                  1.4f,
                  3,
                  {.65f, .48f, .32f},
                  {.4f, .55f, .6f},
                  true},
                 {"나루 / 뱃사공",
                  "호수 건너편에도 이웃들이 살고 있지.",
                  {45, 0, 9},
                  {},
                  0.7f,
                  0,
                  {.65f, .48f, .32f},
                  {.4f, .55f, .6f},
                  true},
                 {"마루 / 재봉사",
                  "귀와 꼬리가 편한 옷이 좋은 옷이지.",
                  {23, 0, 32},
                  {},
                  1.2f,
                  1,
                  {.65f, .48f, .32f},
                  {.4f, .55f, .6f},
                  true},
                 {"여울 / 음악가",
                  "바람과 나뭇잎 소리가 내 악보야.",
                  {3, 0, 30},
                  {},
                  0.9f,
                  2,
                  {.65f, .48f, .32f},
                  {.4f, .55f, .6f},
                  true},
                 {"도토 / 수리공",
                  "높이가 다른 작업대를 만들고 있어.",
                  {-60, 0, -55},
                  {},
                  1.4f,
                  3,
                  {.65f, .48f, .32f},
                  {.4f, .55f, .6f},
                  true},
                 {"소담 / 요리사",
                  "따뜻한 수프 한 그릇이면 마음도 풀리지.",
                  {38, 0, -58},
                  {},
                  0.7f,
                  0,
                  {.65f, .48f, .32f},
                  {.4f, .55f, .6f},
                  true},
                 {"별 / 관측가",
                  "오늘 밤에는 호수에 별이 비칠 거야.",
                  {59, 0, 31},
                  {},
                  1.2f,
                  1,
                  {.65f, .48f, .32f},
                  {.4f, .55f, .6f},
                  true}};
    // Keep encounters outside the required tutorial route and the central village.
    for (Vec3 home : {Vec3{-53, 0, -36}, Vec3{-65, 0, -39}, Vec3{-76, 0, -25}})
    {
        HumanMonster monster;
        monster.home = home;
        monster.position = home;
        monsters.push_back(monster);
    }

    // Deterministic authored groves; reserve wide corridors around quest routes.
    for (int i = 0; i < 72; ++i)
    {
        float x = -43.f + float((i * 17) % 37), z = -40.f + float((i * 11) % 35);
        if (Distance({x, 0, z}, resin) < 4 || (x > -29 && x < -21) || (z > -27 && z < -21) ||
            (x > -20 && z > -20))
            continue;
        float size = 1.5f + float(i % 4) * .23f;
        trees.push_back({{x, 0, z}, size, i % 2});
        obstacles.push_back({{x, 0, z}, .65f, .65f, true});
    }
    for (int i = 0; i < 14; ++i)
    {
        Vec3 p{-35.f + float(i) * 5.f, 0, 27.f + float(i % 2) * 3};
        trees.push_back({p, 1.3f, i % 2});
        obstacles.push_back({p, .6f, .6f, true});
    }
    for (int i = 0; i < 150; ++i)
    {
        Vec3 p{-87.f + float((i * 47) % 169), 0, -81.f + float((i * 31) % 140)};
        if (p.x > -45 && p.x < 45 && p.z > -43 && p.z < 32)
            continue;
        if (std::abs(p.x + 60) < 4 || std::abs(p.z + 60) < 4 || std::abs(p.z - 32) < 4)
            continue;
        bool reserved = false;
        for (const auto& r : residents)
            if (Distance(p, r.home) < 4)
                reserved = true;
        for (const auto& monster : monsters)
        {
            if (Distance(p, monster.home) < monster.patrolRadius + 2.f)
                reserved = true;
        }

        if (reserved || !CanWalk(p))
            continue;
        trees.push_back({p, 1.3f + float(i % 4) * .2f, i % 2});
        obstacles.push_back({p, .6f, .6f, true});
    }
    Reset();
}

World::~World() = default;

void World::StartFirstLevel(std::uint32_t seed)
{
    if (seed == 0 && trainingProgress)
    {
        firstLevel = std::move(trainingProgress);
        firstLevel->leaveRequested = false;
        firstLevel->Enter(*this);
        return;
    }
    if (seed == 0)
        seed = static_cast<std::uint32_t>(std::chrono::steady_clock::now().time_since_epoch().count());

    firstLevel.reset(new FirstLevel(seed));
    trainingProgress.reset();
    firstLevel->Enter(*this);
}

void World::Reset()
{
    giraffe.Cancel();
    neckAction.Reset();
    ++sceneRevision;
    resin = {-25, 0, -24};
    stone = {17, 0, -19};
    lantern = {};
    player = {0, 0, 19};
    camera = player;
    accepted = hasResin = hasStone = repaired = complete = false;
    paused = journal = moving = quit = false;
    running = false;
    movementPhase = 0;
    time = elapsed = finishedTime = yaw = 0;
    zoom = 23;
    friendships = 0;
    speaker.clear();
    dialogue.clear();
    for (auto& r : residents)
        r.position = r.home;
    routeCountdown = 0;
    for (auto& monster : monsters)
    {
        monster.position = monster.home;
        monster.yaw = 0;
        monster.animationPhase = 0;
        monster.waypoint = 0;
    }

    route.clear();
    FindRoute();
}

void World::FindRoute()
{
    CpuScope scope(CpuMetric::Navigation);
    // Small prototype navigation grid. Trails route around homes and the lake.
    constexpr int cols = 91, rows = 76, total = cols * rows;
    int previous[total];
    for (int& p : previous)
        p = -1;
    auto point = [cols](int i)
    {
        return Vec3{-92.f + (i % cols) * 2.f, 0, -86.f + (i / cols) * 2.f};
    };
    auto index = [cols, rows](Vec3 p)
    {
        int x = std::max(0, std::min(cols - 1, int(std::round((p.x + 92) / 2))));
        int z = std::max(0, std::min(rows - 1, int(std::round((p.z + 86) / 2))));
        return z * cols + x;
    };
    Vec3 goal = Goal();
    if (repaired)
        goal = {0, 0, 2};
    int start = index(player), end = index(goal);
    // Nearest reachable node also handles residents adjacent to collision geometry.
    auto nearest = [&](Vec3 p)
    {
        int best = -1;
        float distance = 1e9f;
        for (int i = 0; i < total; ++i)
        {
            Vec3 n = point(i);
            float d = Distance(p, n);
            if (d < distance && CanWalk(n))
            {
                best = i;
                distance = d;
            }
        }
        return best;
    };
    if (!CanWalk(point(start)))
        start = nearest(player);
    if (!CanWalk(point(end)))
        end = nearest(goal);
    route.clear();
    if (start < 0 || end < 0 || complete)
        return;
    std::queue<int> open;
    open.push(start);
    previous[start] = start;
    const int dx[] = {1, -1, 0, 0}, dz[] = {0, 0, 1, -1};
    while (!open.empty() && previous[end] < 0)
    {
        Profiler::Add(PerfCounter::NavigationNodes);
        int at = open.front();
        open.pop();
        for (int d = 0; d < 4; ++d)
        {
            int x = at % cols + dx[d], z = at / cols + dz[d];
            if (x < 0 || x >= cols || z < 0 || z >= rows)
                continue;
            int next = z * cols + x;
            Vec3 n = point(next);
            if (previous[next] < 0 && CanWalk(n) && CanWalk((n + point(at)) * .5f))
            {
                previous[next] = at;
                open.push(next);
            }
        }
    }
    if (previous[end] < 0)
        return;
    for (int at = end; at != start; at = previous[at])
        route.push_back(point(at));
    std::reverse(route.begin(), route.end());
}

bool World::CanWalk(Vec3 p) const
{
    if (firstLevel)
        return firstLevel->CanWalk(p);

    if (p.x < -92 || p.x > 88 || p.z < -86 || p.z > 64)
        return false;
    if (graphRevision == sceneRevision && scene.Find("world"))
        return !scene.Blocks(p);
    float lx = (p.x - 29) / 10.7f, lz = (p.z + 13) / 15.7f;
    if (lx * lx + lz * lz < 1)
        return false;
    if (Distance(p, lantern) < 1.25f)
        return false;
    for (const auto& o : obstacles)
    {
        if (o.circle)
        {
            if (Distance(p, o.center) < o.x + .4f)
                return false;
        }
        else if (std::abs(p.x - o.center.x) < o.x + .4f && std::abs(p.z - o.center.z) < o.z + .4f)
            return false;
    }
    return true;
}

void World::Say(const std::string& name, const std::string& text)
{
    speaker = name;
    dialogue = text;
}

int World::Target() const
{
    int target = -1;
    float best = 2.65f;
    auto offer = [&](Vec3 p, int id)
    {
        float d = Distance(player, p);
        if (d < best)
        {
            best = d;
            target = id;
        }
    };
    for (size_t i = 0; i < residents.size(); ++i)
        if (ActorActive("resident/" + std::to_string(i)))
            offer(residents[i].position, static_cast<int>(i));
    if (!hasResin && ActorActive("resin"))
        offer(resin, 100);
    if (!hasStone && ActorActive("stone"))
        offer(stone, 101);
    // Quest objectives win close ties so roaming residents cannot block progression.
    if (repaired && !complete && Distance(player, lantern) < 3)
        target = 102;
    return target;
}

Vec3 World::Goal() const
{
    if (!accepted)
        return residents[0].position;
    if (!hasResin)
        return resin;
    if (!hasStone)
        return stone;
    if (!repaired)
        return residents[1].position;
    return lantern;
}

std::string World::Objective() const
{
    if (complete)
        return "마을이 밝아졌어요. 고마워요, 이웃님!";
    if (!accepted)
        return "마을 입구에서 피프 만나기";
    if (!hasResin)
        return "숲에서 호박 수지 모으기";
    if (!hasStone)
        return "호숫가에서 햇돌 찾기";
    if (!repaired)
        return "광장의 브루노에게 재료 전하기";
    return "광장의 환영 등불 밝히기";
}

std::string World::Region() const
{
    if (firstLevel)
    {
        int index = firstLevel->CellIndex(player);
        return index >= 0 ? WorldManager::LayerName(firstLevel->layers[index]) : "무한 탐험지 · 위험 구역";
    }
    if (player.x > 14 && player.x < 44 && player.z > -32 && player.z < 5)
        return "햇거울 호수";
    if (player.z < -12 && player.x < 3)
        return "속삭임 숲";
    return "가시울 마을";
}

std::string World::Prompt() const
{
    int t = Target();
    if (t < 0)
        return "황금빛 길을 따라 다음 목표로 가세요";
    if (t == 100)
        return "[좌클릭] 수지를 클릭해 고개 숙여 채집";
    if (t == 101)
        return "[좌클릭] 햇돌을 클릭해 고개 숙여 채집";
    if (t == 102)
        return "[E] 환영 등불 밝히기";
    return std::string("[E] 대화: ") + residents[t].name;
}

void World::Interact(int target)
{
    CpuScope scope(CpuMetric::Interaction);
    if (target == 0 && !accepted)
    {
        accepted = true;
        Say("피프 / 작은 부탁",
            "환영 등불이 꺼졌어. 숲의 호박 수지와 호숫가의 햇돌을 브루노에게 가져다줄래? 황금빛 길을 따라가면 돼.");
    }
    else if (target == 100)
    {
        hasResin = true;
        Say("호박 수지 / 획득", "솔향과 꿀 향이 나는 수지다. 마을 등불에 쓸 숲의 작은 선물을 얻었다.");
    }
    else if (target == 101)
    {
        hasStone = true;
        Say("햇돌 / 획득", "오후 햇살을 머금은 매끈한 돌이다. 브루노라면 빛나게 할 방법을 알 것이다.");
    }
    else if (target == 1 && accepted && hasResin && hasStone && !repaired)
    {
        repaired = true;
        friendships = 2;
        Say("브루노 / 반가워, 이웃님",
            "좋아! 돌을 끼우고 수지로 고정했어. 준비가 끝났으니 네가 불을 밝혀 줄래? 광장 등불 곁에서 E를 눌러 봐.");
    }
    else if (target == 102 && repaired && !complete)
    {
        complete = true;
        finishedTime = elapsed;
        Say("가시울 마을 / 새로운 이웃",
            "환영 등불이 다시 빛난다! 피프와 브루노의 신뢰를 얻었고 이웃들이 모여든다. 작은 친절이 마을을 바꿨다. 계속 탐험하거나 ESC로 쉬어 가자.");
    }
    else if (target >= 0 && target < static_cast<int>(residents.size()))
    {
        if (target == 1 && accepted && !repaired)
            Say(residents[target].name,
                "숲의 호박 수지와 호숫가의 햇돌이 필요해. 순서는 상관없어. 황금빛 길이 안내해 줄 거야.");
        else
            Say(residents[target].name,
                complete ? "따뜻한 불빛 좀 봐! 이제 너도 우리 마을의 이웃이야." : residents[target].line);
    }
}

void World::UpdateMonsters(float dt)
{
    CpuScope scope(CpuMetric::Enemies);
    const Vec3 offsets[] = {{1, 0, 0}, {0, 0, 1}, {-1, 0, 0}, {0, 0, -1}};

    size_t monsterIndex = 0;
    for (auto& monster : monsters)
    {
        if (!ActorActive("monster/" + std::to_string(monsterIndex++)))
            continue;
        const Vec3 goal = monster.home + offsets[monster.waypoint] * monster.patrolRadius;
        const Vec3 direction = goal - monster.position;
        const float distance = Distance(goal, monster.position);

        if (distance < .1f)
        {
            monster.waypoint = (monster.waypoint + 1) % 4;
            continue;
        }

        const Vec3 next = monster.position + direction * (std::min(distance, monster.speed * dt) / distance);
        if (!CanWalk(next))
        {
            monster.waypoint = (monster.waypoint + 1) % 4;
            continue;
        }

        monster.animationPhase += Distance(monster.position, next) * 4.f;
        monster.position = next;
        monster.yaw = std::atan2(direction.x, direction.z);
    }
}

void World::UpdateGameplay(float dt, Input& input)
{
    if (firstLevel)
    {
        if (paused && input.pressed['q'])
            quit = true;

        firstLevel->Update(*this, input, dt);
        if (firstLevel->leaveRequested)
        {
            const bool followStory = !firstLevel->intro.Active();
            trainingProgress = std::move(firstLevel);
            Reset();
            if (followStory)
            {
                Interact(0);
            }
            input.Clear();
        }
        return;
    }

    if (input.pressed['1'])
    {
        StartFirstLevel();
        input.Clear();
        return;
    }

    running = false;
    moving = false;

    if (input.pressed[27])
    {
        paused = !paused;
        input.Consume();
        return;
    }
    if ((paused || complete) && input.pressed['r'])
    {
        Reset();
        input.Clear();
        return;
    }
    if (paused)
    {
        if (input.pressed['q'])
            quit = true;
        input.Consume();
        return;
    }
#ifndef NDEBUG
    if (input.pressed['k'])
    {
        if (accepted && !complete)
        {
            hasResin = hasStone = true;
            if (!repaired)
            {
                Interact(1);
            }
            Interact(102);
        }
        else
        {
            Say("개발자", "진행 중인 퀘스트가 없습니다. 먼저 의뢰를 수락하세요.");
        }
        input.Consume();
        return;
    }
#endif
    if (input.pressed['\t'])
        journal = !journal;
    if (!complete)
        elapsed += dt;
    time += dt;
    routeCountdown -= dt;
    if (routeCountdown <= 0)
    {
        FindRoute();
        routeCountdown = .5f;
    }
    if (!dialogue.empty())
    {
        if (input.pressed['e'] || input.pressed[' '])
        {
            dialogue.clear();
            speaker.clear();
        }
        moving = false;
        input.Consume();
        return;
    }
    giraffe.Update(*this, input, dt);

    UpdateMonsters(dt);

    camera = camera + (player - camera) * (1 - std::exp(-5.f * dt));
    {
        CpuScope scope(CpuMetric::Residents);
        for (size_t i = 0; i < residents.size(); ++i)
        {
            auto& r = residents[i];
            if (!ActorActive("resident/" + std::to_string(i)))
                continue;
            if (complete && i < 8)
            {
                float angle = float(i) * .785398f;
                Vec3 goal{std::cos(angle) * 4, 0, std::sin(angle) * 4};
                Vec3 p = r.position + (goal - r.position) * (dt * .8f);
                if (CanWalk(p))
                    r.position = p;
            }
            else if (r.wander)
            {
                Vec3 p =
                    r.home +
                    Vec3{std::sin(time * .35f + float(i)) * 1.1f, 0, std::cos(time * .35f + float(i)) * .65f};
                if (CanWalk(p))
                    r.position = p;
            }
        }
    }
    if (input.pressed['e'])
    {
        int target = Target();
        if (target != 100 && target != 101)
            Interact(target);
        FindRoute();
        routeCountdown = .5f;
    }
    input.Consume();
}
} // namespace tutorial
