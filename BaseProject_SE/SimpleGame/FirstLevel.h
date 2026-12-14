#pragma once
#include "TutorialWorld.h"
#include "WorldManager.h"
#include "HarvestableObject.h"
#include "InventoryBarLayout.h"
#include "InfiniteWorldManager.h"
#include "AnimalNPC.h"
#include "StartingTutorial.h"
#include "HomeBase.h"
#include "CookingErrand.h"
#include "WorldDevelopment.h"
#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <set>
#include <utility>

namespace tutorial
{
struct PlayerStats : StatComponent
{
    int gold = 0;
    int potions = 3;
    int charms = 0;
    int kills = 0;

    int Attack() const;
    int Defense() const;
};

struct LevelEnemy
{
    HumanMonster actor;
    MonsterVenom venom;
    int level = 1;
    int health = 32;
    int maxHealth = 32;
    float attackCooldown = 0;
    float beeDeathRemaining = 0;
    float hitFlash = 0;
    float routeTimer = 0;
    float moveStall = 0;
    Vec3 nextWaypoint;
};

struct LootBag
{
    std::uint64_t instance = 0;
    Vec3 position;
    int gold = 3;
    int potions = 1;
    int charms = 0;
    float remainingTime = 120;
    bool deathDrop = false;
    bool showDeathMarker = false;
    bool harvestDrop = false;
    bool residentPickup = false;
    Inventory contents;

    bool Empty() const
    {
        return gold == 0 && potions == 0 && charms == 0 && contents.Empty();
    }
};

// A village-centered level with connected random outskirts and optional encounters.
struct InventoryUILayout
{
    static constexpr int Left = 328, Top = 710, SlotWidth = 78, Height = 64;
    static constexpr int CraftLeft = 16, CraftWidth = 140;
    static constexpr int RecipeTop = 172, RecipeHeight = 62;
    static constexpr int CraftListTop = 140, CraftListHeight = 370;
    static constexpr int CraftPageHeight = 76, RecipesPerPage = 5;
    static constexpr int CraftPageTop = 800 - CraftPageHeight - 12;
    static constexpr int CatalogButtonLeft = 48, CatalogButtonWidth = 76;
    static constexpr int ReturnLeft = 1136, ReturnTop = 711, ReturnSize = 76;
    static constexpr int ShopBuyLeft = 394, ShopBuyWidth = 107, ShopBuyHeight = 36;
    static constexpr int ShopTabLeft = 102, ShopTabTop = 305, ShopTabWidth = 80, ShopTabHeight = 34;
    static constexpr int ShopTabCount = 5;
    static constexpr int ShopExpandTop = 225, ShopItemTop = 350, ShopItemStep = 49;
    static constexpr int DetailLeft = 166, DetailTop = 220, DetailWidth = 300, DetailHeight = 370;
    static constexpr int MakeLeft = 216, MakeTop = 516, MakeWidth = 200, MakeHeight = 34;
    static constexpr int CatalogLeft = CatalogButtonLeft, CatalogTop = 90, CatalogWidth = 510, CatalogHeight = 592;
    static constexpr int CatalogContentLeft = CatalogLeft + 54;
    static constexpr int CategoryLeft = CatalogContentLeft, CategoryTop = 174, CategoryWidth = 100, CategoryHeight = 40;
    static constexpr int CatalogGridLeft = CatalogContentLeft, CatalogGridTop = 230, CatalogCell = 64;
    static constexpr int CatalogMakeLeft = CatalogContentLeft + 236, CatalogMakeTop = 615;
    static constexpr int CatalogMakeWidth = 160, CatalogMakeHeight = 38;

    static bool Contains(float x, float y, int left, int top, int width, int height)
    {
        return x >= left && y >= top && x < left + width && y < top + height;
    }

    static constexpr int GridLeft = 513, GridTop = 241, GridCell = 99;
    static constexpr int GridColumns = 6, GridRows = 4;
};

struct BaseShopItem
{
    ResourceItem kit = ResourceItem::Count;
    int price = 0;
};

class FirstLevel
{
    friend class SaveSystem;

public:
    static constexpr int Side = GeneratedWorld::Side;
    static constexpr int CellCount = Side * Side;
    static constexpr float CellSize = GeneratedWorld::CellSize;
    static constexpr float HalfSize = GeneratedWorld::HalfSize;

    explicit FirstLevel(std::uint32_t seed, bool legacyStart = false,
                        WorldTerrain terrain = WorldTerrain::CampsiteOnly);
    WorldTerrain Terrain() const
    {
        return terrainGeneration;
    }
    float ResourceScatter() const
    {
        return Terrain() >= WorldTerrain::WiderResourceScatter ? 1.5f
               : Terrain() == WorldTerrain::ScatteredResources ? .9f
                                                               : 0.f;
    }
    bool SharesBiome() const
    {
        return Terrain() == WorldTerrain::SharedBiome || Terrain() == WorldTerrain::StreamLakes ||
               Terrain() == WorldTerrain::VariedLakes || Terrain() >= WorldTerrain::BiomeResources;
    }

    bool UsesLegacyStart() const
    {
        return legacyStartLayout;
    }

    void Enter(World& world);
    void EnableBaseCamp();
    void StartBaseTutorial();
    bool ResidentOnSchedule(const AnimalNPC& animal, const TimeWeatherState& time) const;
    BaseTutorial baseTutorial;
    bool HasBaseCamp() const;
    bool InBaseCamp(Vec3 position) const;
    bool NearTravelHatch(Vec3 position) const;
    const char* ResidentDailyActivity(size_t index) const;
    WorldDevelopment::ResidentProfession ResidentProfessionAt(size_t index) const;
    int ResidentMaxVitality(size_t index) const;
    bool ResidentLantern(Vec3& position) const;
    bool CanFillBucket(Vec3 position) const;
    bool CanUseReturnButton(const World& world) const;
    bool CanUseHomeButton(const World& world) const;
    float CurrentBaseCampHalfSize() const;
    int BaseExpansionPrice() const;
    static const std::array<BaseShopItem, 6>& BaseShopItems(int category);
    int baseShopCategory = 0;
    bool baseShopOpen = false;
    Vec3 TravelHatch(Vec3 position) const;
    static Vec3 BaseCampCenter();
    static constexpr float BaseCampHalfSize = 12.f;
    static constexpr int BaseCampResourceCount = 2;
    void Update(World& world, Input& input, float dt);
    void HandleInventoryInput(World& world, Input& input);
    bool CanWalk(Vec3 position, bool legacyFurniture = false) const;
    bool Connected() const;
    bool ClearSegment(Vec3 from, Vec3 to) const;
    Vec3 NextStep(Vec3 from, Vec3 to) const;
    void ResolveNeckHit(World& world, Vec3 head, NeckAction action);
    bool CanDismantleFacility(const HomeFacility& facility, Vec3 player) const;
    void DropTreeMaterials(Vec3 position, const std::string& resourceId);
    Vec3 CellCenter(int index) const;
    Vec3 ObstaclePosition(int index) const;
    bool IsTreeObstacle(int index) const;
    int CellIndex(Vec3 position) const;
    std::string Objective() const;
    Vec3 GuidePosition() const;
    Vec3 TutorialGoal(Vec3 from) const;
    bool GuardCleared() const;
    int Defense() const
    {
        return stats.Defense() + (inventory.Equipped(ResourceItem::ShellVest) ? 3 : 0);
    }
    void UseScene(const SceneGraph* graph);
    bool CanHarvest(const HarvestableObject& resource, Vec3 from, Vec3 head) const;

    std::uint32_t seed;
    // 0: ground, 1: rock, 2: water, 3: house. All ground cells remain connected.
    std::array<unsigned char, CellCount> cells{};
    std::array<WorldLayer, CellCount> layers{};
    std::array<Color, CellCount> groundColors{};
    std::array<Biome, CellCount> groundBiomes{};
    std::vector<LevelEnemy> enemies;
    std::vector<LootBag> loot;
    struct WeaponShot
    {
        Vec3 position;
        Vec3 origin;
        Vec3 direction;
        float distance = 0.f;
        float elapsed = 0.f;
        bool active = false;
        bool returning = false;
        bool wilderness = false;
        std::uint64_t strike = 0;
        std::vector<std::string> hits;
    };
    WeaponShot boomerang, coconutBomb;
    Vec3 bombImpact;
    float bombFlash = 0.f;
    bool StartCraftedAttack(World& world, Vec3 target);
    struct Settlement : VillageEconomy
    {
        enum class PropKind
        {
            Fence, Gate, Campfire, RockingChair, Lantern, DryingRack, Shelf, Garden, WaterBucket, House
        };
        struct Prop
        {
            PropKind kind;
            Vec3 position;
            float scale;
            float yaw;
            int stage;
            ActorCollider collider;
            int replacedAtStage = 0;

            bool IsPresent(std::int64_t fundedProjects) const
            {
                return fundedProjects >= stage && (replacedAtStage == 0 || fundedProjects < replacedAtStage);
            }
        };
        int anchor = 0;
        Biome biome = Biome::Grassland;
        Vec3 plaza;
        Vec3 workshop;
        Vec3 garden;
        int footprintMinCell = 0;
        int footprintMaxCell = 0;
        std::vector<Prop> props;

        Vec3 PlazaFire() const
        {
            return plaza + Vec3{0, 0, 2.5f};
        }
        int firstHouse = 0;
        int houseCount = 0;
        int mayor = -1;


        std::string Id(std::uint32_t seed) const;
        const char* Name() const;
    };

    static constexpr int SettlementHouseCount = 4;
    static constexpr int LegacySettlementHouseCount = 3;
    static constexpr float SettlementHouseWidth = 3.8f;
    static constexpr float SettlementHouseRenderSize = SettlementHouseWidth * 1.41421356f;
    static constexpr float SettlementHouseRenderScale = SettlementHouseRenderSize * .7f;
    void EnableSettlements(int houseCount = SettlementHouseCount, bool compactLayout = true,
                           bool prepareArrivals = true, bool prepareLateArrivals = true,
                           bool spacedLayout = true, bool harvestScenery = true);
    void EnableSceneryHarvest();
    std::pair<Vec3, Vec3> SettlementBounds(const Settlement& village, bool expanded) const;
    void PrepareSettlementArrivals();
    void PrepareLateSettlementArrivals();
    void RefreshSettlementArrivals();
    int SettlementLayoutHouseCount() const { return settlementLayoutHouseCount; }
    bool UsesCompactSettlementLayout() const { return compactSettlementLayout; }
    bool UsesSpacedSettlementLayout() const { return spacedSettlementLayout; }
    const Settlement* HouseSettlement(size_t house) const;
    std::int64_t HouseResidentLevel(size_t house) const;
    const Settlement* ResidentSettlement(size_t index) const;
    bool SettlementsEnabled() const { return settlementsEnabled; }
    std::vector<Settlement> settlements;
    std::vector<House> houses;
    std::vector<Resident> residents;
    std::vector<AnimalNPC> animals;
    static constexpr float ConversationGestureDuration = 1.35f;
    int speakingResident = -1;
    bool dislikedGiftReaction = false;
    int dialogueResident = -1;
    int dialogueLine = 0;
    std::string rewardDialogue;
    Vec3 dialoguePosition{};
    std::string dialogueVisitor;
    std::string ResidentDialogueText() const;
    bool ResidentDialogueAnchor(const World& world, Vec3& anchor) const;
    bool AdvanceResidentDialogue(World& world);
    int StreamResidentRelationship(const std::string& id) const;
    bool ResidentInvitationPending() const;
    struct ResidentTrade
    {
        std::string actor;
        int resident = -1;
        int slot = -1;
        ItemSlot offered;
        ResourceItem premium = ResourceItem::Count;
        int Price() const
        {
            return WorldDevelopment::SalePrice(offered.item) * (offered.item == premium ? 2 : 1);
        }
    } residentTrade;
    float conversationGestureRemaining = 0.f;
    static constexpr float GiftExchangeDuration = .90f;
    struct GiftExchange
    {
        int resident = -1;
        ResourceItem item = ResourceItem::Count;
        float remaining = 0.f;
        bool playerReceives = false;
        float Progress() const { return 1.f - remaining / GiftExchangeDuration; }
        float Reach() const { return std::sin(Progress() * 3.14159265f); }
    } giftExchange;
    std::array<Vec3, 3> herbSites{};
    std::array<bool, 3> herbsCollected{};
    bool errandActive = false;
    int errandsCompleted = 0;
    bool guardActive = false;
    bool guardCompleted = false;
    PlayerStats stats;
    enum class HarvestSound
    {
        None,
        Gather,
        StoneHit,
        StoneBreak,
        WoodChop,
        WoodSplit,
        CarrotPull,
        BucketFill,
        FurniturePlace,
        TilePlace
    };
    bool playerHitSoundPending = false;
    bool questCompleteSoundPending = false;
    bool itemMadeSoundPending = false;
    bool foodEatSoundPending = false;
    MonsterVenom playerVenom;
    enum class MonsterSound : size_t
    {
        Bee,
        Scorpion,
        PillbugRoll,
        PillbugImpact,
        Count
    };
    struct MonsterSoundCue
    {
        bool pending = false;
        Vec3 position;
    };
    std::array<MonsterSoundCue, static_cast<size_t>(MonsterSound::Count)> monsterSounds{};
    Vec3 harvestSoundPosition;
    HarvestSound pendingHarvestSound = HarvestSound::None;
    StartingTutorial intro = StartingTutorial::SurvivalStart();
    bool welcomeActive = false;
    bool welcomeResin = false, welcomeStone = false, welcomeRepaired = false, welcomeComplete = false;
    Vec3 welcomeResinPosition, welcomeStonePosition;
    void StartWelcome(World& world);
    void SyncWelcome(World& world) const;
    Inventory inventory;
    HomeBase home;
    CookingErrand cookingErrand;
    int CookingResidentIndex() const;
    bool InteractCookingErrand(World& world);
    ResourceItem pendingPlacement = ResourceItem::Count;
    std::uint64_t movingFurniture = 0;
    Vec3 placementPosition;
    int placementQuarterTurns = 0;
    bool placementValid = false;
    PlacementFailure placementFailure = PlacementFailure::None;
    bool placementPreviewVisible = false;
    std::uint64_t openStorage = 0;
    std::string openVillageChest;
    size_t villageChestPage = 0;
    static constexpr size_t VillageChestPageSize = 12;
    const VillageEconomy* VillageChestContents(Vec3 player) const;
    bool CanPlaceFacility(Vec3 position, Vec3 player, bool restoring = false,
                          ResourceItem decoration = ResourceItem::Count, int quarterTurns = 0,
                          std::uint64_t ignoredFacility = 0) const;
    static const char* PlacementFailureText(PlacementFailure failure);
    bool PlaceFacility(World& world, Vec3 position);
    ResourceItem PlacementItem() const;
    bool HandleFurnitureMove(World& world, Input& input);
    bool NearFacility(Vec3 position, FacilityKind kind) const;
    bool NearCookingHeat(Vec3 position) const;
    bool NearInstalledPot(Vec3 position) const;
    unsigned discoveryMask = 0;
    bool notebookOpen = false;
    bool InteractFacility(World& world, bool displayOnly = false);
    const HomeFacility* FindInteractionFacility(const World& world, bool displayOnly, bool moving = false) const;
    int FindInteractionResident(const World& world) const;
    bool CanShowWorldHover(const Input& input) const;
    bool EatSelectedFood();
    bool StoreOverflow(Inventory contents, Vec3 position);
    void SeedLooseSupplies();
    bool DropInventorySlot(World& world, int index, Vec3 target);
    void HandleInventoryDrag(World& world, Input& input);
    int dragSlot = -1;
    float dragUIX = 0, dragUIY = 0;
    bool craftingOpen = false;
    bool craftingCatalog = false;
    int craftingCategory = 0;
    int selectedRecipe = -1;
    int craftingPage = 0;

    bool RecipeUnlocked(int index) const
    {
        if (index < 0 || index >= int(CraftingSystem::Recipes().size()))
        {
            return false;
        }
        if (baseTutorial.stage == BaseTutorialStage::Tools)
        {
            const ResourceItem item = CraftingSystem::Recipes()[index].output;
            return (item == ResourceItem::Axe && !baseTutorial.axe) ||
                   (item == ResourceItem::Pickaxe && !baseTutorial.pickaxe);
        }
        if (intro.survivalMode)
        {
            return CraftingSystem::Recipes()[index].unlock != RecipeUnlock::CookingErrandReward ||
                   cookingErrand.Completed();
        }
        if (!intro.Active())
        {
            return CraftingSystem::Recipes()[index].unlock != RecipeUnlock::CookingErrandReward ||
                   cookingErrand.Completed();
        }
        switch (CraftingSystem::Recipes()[index].unlock)
        {
        case RecipeUnlock::FirstPickaxe:
            return intro.stage == 2 && !intro.pickaxe;
        case RecipeUnlock::FirstAxe:
            return intro.stage == 2 && !intro.axe;
        case RecipeUnlock::FirstCoat:
            return intro.stage == 4 && !intro.coat;
        default:
            return false;
        }
    }

    CraftAvailability RecipeAvailability(int index, Vec3 player = {}) const
    {
        if (index < 0 || index >= int(CraftingSystem::Recipes().size()))
        {
            return {};
        }
        return CraftingSystem::Evaluate(inventory,
                                        CraftingSystem::Recipes()[index],
                                        RecipeUnlocked(index),
                                        NearCookingHeat(player),
                                        NearInstalledPot(player));
    }

    int inventoryPage = 0;
    std::string humanInteractionTarget;
    InfiniteWorldManager infiniteWorld;
    std::vector<HarvestableObject> resources;
    float attackVisual = 0;
    float hurtVisual = 0;
    static constexpr float PickupSeconds = .68f;
    float pickupVisual = 0;
    struct SeatState
    {
        std::uint64_t facility = 0;
        Vec3 offset;
        float height = 0.f;
        float blend = 0.f;
        float rockTime = 0.f;
        bool rising = false;
        float Weight() const { return blend * blend * (3.f - 2.f * blend); }
        float Pitch() const { return .065f * Weight() * std::sin(rockTime * 2.6f); }
    } seat;
    void UpdateSeating(World& world, Input& input, float dt);
    static constexpr float ConsumeSeconds = .85f;
    float consumeVisual = 0.f;
    ResourceItem consumedItem = ResourceItem::Count;
    float happyVisual = 0;
    float surpriseVisual = 0;
    float deathTimer = 0;
    std::string notice;
    float noticeTimer = 0;

    struct SurvivalHealthChange
    {
        std::int64_t timestampMs;
        int delta;
        const char* reason;
    };
    const std::deque<SurvivalHealthChange>& SurvivalHealthHistory() const
    {
        return survivalHealthHistory;
    }

    struct MonitorEvent
    {
        const char* category;
        std::string label;
        std::string detail;
    };
    const std::deque<MonitorEvent>& MonitorEvents() const
    {
        return monitorEvents;
    }

private:
    void BuildSettlementProps(Settlement& village) const;
    void AddSettlementArrival(const Settlement& village, int house, int stage, const char* name);
    PlacementFailure CheckFacilityPlacement(Vec3 position, Vec3 player, bool restoring,
                                             ResourceItem decoration, int quarterTurns,
                                             std::uint64_t ignoredFacility = 0) const;
    void ReportPlacementFailure(ResourceItem item, Vec3 position, PlacementFailure failure, bool moving);
    std::deque<MonitorEvent> monitorEvents;
    void RecordMonitorEvent(const char* category, std::string label, std::string detail);
    void AwardResidentGrowth(size_t index, WorldDevelopment::LifeEvent event);
    void AwardPlayerGrowth(int experience, const char* reason);
    std::deque<SurvivalHealthChange> survivalHealthHistory;
    void RecordSurvivalHealthChange(int delta, const char* reason);
    float dragStartX = 0, dragStartY = 0;
    ItemSlot dragOriginal;
    int cookingConfirmation = 0;
    bool TryStartResidentTrade(World& world, int slot, Vec3 cursor);
    void GiveResidentTradeGift(World& world, int target, int slot);
    WorldManager worldManager;
    const SceneGraph* collisionScene = nullptr;
    bool baseCampEnabled = false;
    int baseExpansion = 0;
    static constexpr int MaximumBaseExpansion = 2;
    void HandleBaseShopInput(World& world, Input& input);
    void HandleResidentTrade(World& world, Input& input);
    bool TravelThroughHatch(World& world, bool shortcut = false);
    void TravelBetweenRegions(World& world, bool leavingBase);
    static constexpr int InvitationDialogueLine = 4;
    static constexpr int RecruitmentDialogueLine = 5;
    int centralRecruitCandidate = -1;
    std::string streamRecruitCandidate;
    bool BeginMayorRecruitment();
    int FindCentralVillageRecruit(const Settlement& village, bool affordableOnly) const;
    bool RecruitCentralHunter(World& world, Settlement& village, size_t index);
    void RecruitForVillageVacancies(World& world, float dt);
    float vacancyRecruitmentScan = 0.f;
    void ResolveMayorRecruitment(World& world, bool accepted);
    bool declinedInvitation = false;
    bool CanInviteResident(size_t index) const;
    bool FindBaseVisitorPosition(size_t index, Vec3& position) const;
    void ResolveResidentInvitation(World& world, bool accepted);
    void RecordBaseTutorialHarvest(ResourceItem item, Vec3 position);
    void CompleteBaseGreeting(int gain);
    std::uint64_t nextLootInstance = 1;
    float invulnerability = 0;

    void Generate(std::uint32_t newSeed, bool legacyStart = false,
                  WorldTerrain terrain = WorldTerrain::CampsiteOnly);
    WorldTerrain terrainGeneration = WorldTerrain::CampsiteOnly;
    bool settlementsEnabled = false;
    int settlementLayoutHouseCount = SettlementHouseCount;
    bool compactSettlementLayout = true;
    bool spacedSettlementLayout = true;
    void PaySettlementIncome(size_t resident, int amount);
    bool InspectSettlement(Vec3 position);
    bool legacyStartLayout = false;
    void MovePlayer(World& world, const Input& input, float dt);
    bool Sit(World& world, const HomeFacility& facility);
    void Attack(World& world, Vec3 head);
    void UpdateCraftedWeapons(World& world, float dt);
    void ResolveCraftedDamage(World& world, Vec3 center, float radius, int damage, std::uint64_t strike,
                              bool wilderness, const std::function<bool(Vec3)>& inShape,
                              std::vector<std::string>* hits = nullptr);
    std::uint64_t staffStrike = 0;
    std::uint64_t nextProjectileStrike = std::uint64_t{1} << 63;
    void DefeatLevelEnemy(LevelEnemy& enemy);
    void DropMonsterReward(MonsterSpecies species, Vec3 position, bool seasonalBoss = false);
    void DropMonsterReward(const HumanNPC& monster);
    void UpdateEnemies(World& world, float dt);
    void BeginDeath(World& world);
    void RemoveExpiredLoot();
    bool RecoverLoot(World& world);
    bool ResidentDroppedSupply(World& world, Vec3 position, Vec3 home, Vec3& target, ResourceItem& item);
    void DismantleFacility(World& world, const std::string& target);
    void Notify(const std::string& message);
    std::string ConversationReward(World& world, size_t resident, std::string* rewardLine = nullptr);
    void StartGiftExchange(World& world, size_t resident, ResourceItem item, bool playerReceives);
    void ReactToAffectionGain(size_t resident, int gain);
    void ShareResidentRelationship(size_t resident);
    void MergeResidentRelationships();
    int TalkToStreamResident(World& world, const std::string& id);
    std::set<std::string> rewardedStreamConversations;
    unsigned streamConversationDay = 0;
    void Interact(World& world, bool developerCompletion = false);
    void AcceptGuardMission(World& world);
    std::vector<Vec3> ResidentRoute(Vec3 from, Vec3 destination) const;
    Vec3 OwlDeparture(Vec3 home) const;
    void UpdateResidents(World& world, float dt);
    int residentRecoveryRoutes = 0;
    void SpawnResidentSuccessor(size_t index);
    bool InsideResidentVillage(size_t index, Vec3 position) const;
    bool UpdateResidentEncounter(World& world, size_t index, float dt);
    bool UpdateResidentSupplies(World& world, size_t index, int activityDay, float dt, bool& routeUsed,
                                bool recoveryOnly = false);
    bool UpdateResidentFacilityRest(size_t index, float dt, bool& routeUsed);
    bool UpdateResidentGarden(World& world, size_t index, float dt, bool& routeUsed);
    bool UpdateResidentExpedition(size_t index, int activityDay, float dt, bool& routeUsed);
    bool UpdateResidentRoutine(World& world, size_t index, int activityDay, float dt, bool& routeUsed);
    bool UpdateResidentForage(World& world, size_t index, int activityDay, float dt, bool& routeUsed);
    bool HitResident(World& world, size_t index, int damage, const HumanNPC& attacker);
    void CallResidentForHelp(World& world, size_t index, const HumanNPC& attacker);
    void FinishResidentEncounter(size_t index, bool playerHelped);
    bool MoveResidentStep(size_t index, Vec3 destination, float speed, float dt);
    void EnsureResidentBiomes();
    std::vector<Vec3> FindResidentShade(Vec3 from) const;
    void ChooseVisitorFurniture(const World& world, Vec3 from, AnimalNPC& animal);
};
} // namespace tutorial
