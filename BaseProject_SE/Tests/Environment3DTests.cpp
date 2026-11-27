#include "../SimpleGame/Environment3D.h"
#include <cassert>
#include <cstdio>
using namespace tutorial;

int main()
{
    for (int i = 0; i < int(ResourceItem::Count); ++i)
    {
        assert(EnvironmentModelForDrop(static_cast<ResourceItem>(i)) != EnvironmentModel::Count);
    }
    assert(EnvironmentModelForDrop(ResourceItem::Count) == EnvironmentModel::Count);
    assert(EnvironmentModelForDrop(ResourceItem::Wood) == EnvironmentModel::WoodDrop);
    assert(EnvironmentModelForDrop(ResourceItem::Stone) == EnvironmentModel::Rock);
    assert(EnvironmentModelForDrop(ResourceItem::Axe) == EnvironmentModel::Axe);
    assert(EnvironmentModelForDrop(ResourceItem::Pickaxe) == EnvironmentModel::Pickaxe);
    assert(EnvironmentModelForDrop(ResourceItem::Rope) == EnvironmentModel::RopeDrop);
    assert(EnvironmentModelForDrop(ResourceItem::FiberBag) == EnvironmentModel::BagDrop);
    assert(EnvironmentModelForDrop(ResourceItem::RainCover) == EnvironmentModel::CoverDrop);
    assert(EnvironmentModelForDrop(ResourceItem::Resin) == EnvironmentModel::ResinDrop);
    assert(EnvironmentModelForHarvest(ResourceItem::Banana) == EnvironmentModel::BananaTree);
    assert(EnvironmentModelForHarvest(ResourceItem::Coconut) == EnvironmentModel::PalmTree);
    assert(EnvironmentModelForHarvest(ResourceItem::Wood) == EnvironmentModel::Tree);
    assert(EnvironmentModelForHarvest(ResourceItem::Seaweed) == EnvironmentModel::Seaweed);
    assert(EnvironmentModelForHarvest(ResourceItem::Snail) == EnvironmentModel::HeldSnail);
    assert(EnvironmentModelForHarvest(ResourceItem::Stone) == EnvironmentModel::Rock);
    assert(EnvironmentModelForDrop(ResourceItem::Banana) == EnvironmentModel::BananaFruit);
    assert(EnvironmentModelForDrop(ResourceItem::Seaweed) == EnvironmentModel::Seaweed);
    assert(EnvironmentModelForHeldItem(ResourceItem::Banana) == EnvironmentModel::BananaFruit);
    assert(EnvironmentModelForHeldItem(ResourceItem::Coconut) == EnvironmentModel::HeldCoconut);
    assert(EnvironmentModelForHeldItem(ResourceItem::MushroomSoup) == EnvironmentModel::FoodSoup);
    assert(EnvironmentModelForHeldItem(ResourceItem::ClayPot) == EnvironmentModel::ClayPot);
    assert(HeldItemUsesLeftHand(ResourceItem::Banana));
    assert(HeldItemUsesLeftHand(ResourceItem::MushroomSoup));
    assert(!HeldItemUsesLeftHand(ResourceItem::ClayPot));
    assert(!HeldItemUsesLeftHand(ResourceItem::Axe));
    assert(!HeldItemUsesLeftHand(ResourceItem::Torch));
    assert(EnvironmentModelForHeldItem(ResourceItem::Stone) == EnvironmentModel::Count);
    assert(EnvironmentModelForHeldItem(ResourceItem::FiberBag) == EnvironmentModel::Count);
    assert(EnvironmentModelForHeldItem(ResourceItem::RainCover) == EnvironmentModel::Count);
    assert(EnvironmentModelForHeldItem(ResourceItem::Torch) == EnvironmentModel::Count);
    assert(EnvironmentModelForHeldItem(ResourceItem::HerbalPoultice) == EnvironmentModel::Count);
    assert(EnvironmentModelForSprite("player", 16) == EnvironmentModel::Count);
    assert(EnvironmentModelForSprite("resident/0", 0) == EnvironmentModel::Count);
    assert(EnvironmentModelForSprite("resident/1", 5) == EnvironmentModel::Count);
    assert(EnvironmentModelForSprite("human/0", 8) == EnvironmentModel::Count);
    assert(EnvironmentModelForSprite("loot/0", 14) == EnvironmentModel::Count);
    assert(EnvironmentModelForSprite("resource/0", 11) == EnvironmentModel::Rock);
    assert(EnvironmentModelForSprite("stone", 11) == EnvironmentModel::Rock);
    assert(EnvironmentModelForSprite("stream/42/0/0/resource/0", 11) == EnvironmentModel::Rock);
    assert(EnvironmentModelForSprite("loot/stone", 11) == EnvironmentModel::Count);
    assert(EnvironmentModelForSprite("item/stone", 11) == EnvironmentModel::Count);
    assert(EnvironmentModelForSprite("resource/0", 14) == EnvironmentModel::Count);
    assert(EnvironmentModelForSprite("house/0", 12) == EnvironmentModel::House);
    assert(EnvironmentModelForSprite("tree/0", 10) == EnvironmentModel::Tree);
    assert(EnvironmentModelForSprite("stream/resource/0", 10) == EnvironmentModel::Tree);
    assert(EnvironmentModelForSprite("cell/0", 11) == EnvironmentModel::Rock);
    assert(EnvironmentModelForSprite("lantern", 13) == EnvironmentModel::Lantern);
    assert(EnvironmentLodForDistance(EnvironmentModel::Tree, 10, 20) == EnvironmentLod::High);
    assert(EnvironmentLodForDistance(EnvironmentModel::BananaTree, 20, 20) == EnvironmentLod::Low);
    assert(EnvironmentLodForDistance(EnvironmentModel::PalmTree, 40, 20) == EnvironmentLod::Culled);
    assert(EnvironmentLodForDistance(EnvironmentModel::Tree, 100, 20, true) == EnvironmentLod::High);
    assert(EnvironmentLodForDistance(EnvironmentModel::Chest, 100, 20) == EnvironmentLod::High);
    assert(LowEnvironmentModel(EnvironmentModel::Rock) == EnvironmentModel::LowRock);
    assert(LowEnvironmentModel(EnvironmentModel::Tree) == EnvironmentModel::LowTree);
    std::puts("PASS: environment representation boundaries unchanged.");
}
