#pragma once
#include "HarvestableObject.h"
#include <algorithm>
#include <string>

namespace tutorial
{
enum class BaseTutorialStage
{
    Disabled,
    Tools,
    Meal,
    NightExploration,
    Greeting,
    Complete
};

struct BaseTutorial
{
    BaseTutorialStage stage = BaseTutorialStage::Disabled;
    bool axe = false;
    bool pickaxe = false;
    bool wood = false;
    bool stone = false;
    bool roasted = false;
    bool ate = false;
    bool exploredHarvest = false;
    bool explorationStarted = false;
    int fruitChoice = 0;

    bool ChoosingFruit() const
    {
        return stage == BaseTutorialStage::Tools && axe && pickaxe;
    }

    bool Active() const
    {
        return stage >= BaseTutorialStage::Tools && stage < BaseTutorialStage::Complete;
    }
};

// Session-owned mission state. Dr. Park is narration only, never a world Actor.
class StartingTutorial
{
public:
    // Legacy saves retain the resident-driven eight-step course. New games use one optional briefing.
    bool survivalMode = false;

    static StartingTutorial SurvivalStart()
    {
        StartingTutorial intro;
        intro.survivalMode = true;
        return intro;
    }

    int StageCount() const
    {
        return survivalMode ? 1 : 8;
    }

    int stage = 0;
    bool speaking = true;
    int bananas = 0, seaweed = 0, wood = 0, stone = 0;
    bool pickaxe = false, axe = false, coat = false;
    bool talked = false, gifted = false, humanContact = false;
    int resident = -1;
    bool talkRewarded = false;
    double protectedSeconds = 0;

    bool Active() const
    {
        return stage < StageCount();
    }

    std::string Progress() const
    {
        if (survivalMode)
        {
            return "식량·도구·기후 용품을 준비하고 빈 땅에 거점을 설치하세요";
        }
        switch (stage)
        {
        case 1:
            return "바나나 " + std::to_string(bananas) + "/2 · 미역 " + std::to_string(seaweed) + "/4";
        case 2:
            return std::string("곡괭이 ") + (pickaxe ? "완료" : "미제작") + " · 도끼 " +
                   (axe ? "완료" : "미제작");
        case 3:
            return "목재 " + std::to_string(wood) + "/4 · 돌 " + std::to_string(stone) + "/2";
        case 4:
            return coat ? "방한복 슬롯을 선택해 착용하기" : "왼쪽 제작 → 방한복 → 만들기";
        case 5:
            return talked ? "같은 주민에게 목재 선택 후 G 두 번" : "활동 중인 주민 가까이 R 대화";
        case 6:
            return humanContact ? "중앙 마을로 귀환하기" : "동쪽 X64 / Z0 탐험 후 귀환";
        default:
            return "R로 박박사 안내 확인";
        }
    }

    const char* Title() const
    {
        if (survivalMode)
        {
            return Active() ? "생존의 첫날" : "자유 생존";
        }
        static const char* titles[] = {"새로운 이웃",
                                       "꼬리를 이용한 첫 채집",
                                       "내 손으로 만드는 도구",
                                       "도구로 넓어지는 채집",
                                       "한기에 대비하는 옷",
                                       "인사와 작은 선물",
                                       "경계 밖의 탐험",
                                       "이제 나의 첫 하루",
                                       "시작 튜토리얼 완료"};
        return titles[std::max(0, std::min(8, stage))];
    }

    const char* Explanation() const
    {
        if (survivalMode)
        {
            return "하루는 실제 8분이야. 식량을 모으고 왼쪽 제작에서 도구·기후 용품·거점을 준비해. 주민 의뢰는 선택이야. 사망 시 물품은 그 자리에 남으니 돌아가 R로 회수하자.";
        }
        static const char* lines[] = {
            "나는 박박사야. 네 첫 하루를 함께 안내할게. WASD 또는 땅 클릭으로 이동해 봐.",
            "초록 표식의 바나나와 미역을 클릭해 꼬리로 채집해. 바나나 2개와 미역 4개를 모으자.",
            "왼쪽 제작을 누르고 곡괭이와 도끼 그림을 선택한 뒤 만들기를 눌러. 목재·돌 5개씩을 쓰면 돼.",
            "창을 닫고 도구 슬롯을 선택해. 도끼로 목재 4개, 곡괭이로 돌 2개를 채집하자.",
            "한기가 몰려와! 왼쪽 제작에서 방한복 그림을 고르고 만들기를 눌러. 가방의 방한복을 선택해 착용하자.",
            "활동 시간인 동물 주민에게 R로 인사해. 목재를 선택하고 G 두 번으로 같은 주민에게 선물하자.",
            "동쪽 길로 나가 탐험지를 살펴보자. 벌 몬스터를 피해 중앙으로 돌아오면 돼.",
            "잘했어! 이제 마을의 첫 불빛 이야기로 이어갈게. 피프의 부탁을 듣고 환영등을 밝혀 보자.",
            "이제 네 하루를 자유롭게 만들어 봐."};
        return lines[std::max(0, std::min(8, stage))];
    }

    void Next()
    {
        if (Active())
        {
            ++stage;
            speaking = Active();
        }
    }

    void Acknowledge()
    {
        if (survivalMode || stage == 0 || stage == 7)
        {
            Next();
        }
        else
        {
            speaking = false;
        }
    }

    void Gathered(ResourceItem item, int amount = 2)
    {
        if (!Active())
            return;
        if (item == ResourceItem::Banana)
            bananas += amount;
        if (item == ResourceItem::Seaweed)
            seaweed += amount;
        if (item == ResourceItem::Wood)
            wood += amount;
        if (item == ResourceItem::Stone)
            stone += amount;
    }

    void Crafted(ResourceItem item)
    {
        if (!Active())
            return;
        pickaxe = pickaxe || item == ResourceItem::Pickaxe;
        axe = axe || item == ResourceItem::Axe;
        coat = coat || item == ResourceItem::WinterCoat;
    }

    bool Ready(bool returnedToVillage) const
    {
        if (survivalMode)
        {
            return false;
        }
        switch (stage)
        {
        case 1:
            return bananas >= 2 && seaweed >= 4;
        case 2:
            return pickaxe && axe;
        case 3:
            return wood >= 4 && stone >= 2;
        case 4:
            return coat && protectedSeconds >= 1;
        case 5:
            return talked && gifted;
        case 6:
            return humanContact && returnedToVillage;
        default:
            return false;
        }
    }
};
} // namespace tutorial
