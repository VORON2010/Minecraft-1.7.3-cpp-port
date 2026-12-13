#include "client/renderer/entity/ZombieRenderer.h"

#include <cmath>

#include "client/model/HumanoidModel.h"
#include "client/model/ZombieVillagerModel.h"
#include "util/Mth.h"
#include "world/entity/monster/Zombie.h"

ZombieRenderer::ZombieRenderer(EntityRenderDispatcher &dispatcher) : HumanoidMobRenderer(dispatcher, true, false)
{
	zombieModel = std::make_shared<HumanoidModel>();
	zombieArmor1 = std::make_shared<HumanoidModel>(1.0f);
	zombieArmor2 = std::make_shared<HumanoidModel>(0.5f);
	villagerModel = std::make_shared<ZombieVillagerModel>();
	villagerArmor1 = std::make_shared<ZombieVillagerModel>(1.0f, 0.0f, true);
	villagerArmor2 = std::make_shared<ZombieVillagerModel>(0.5f, 0.0f, true);
	setModel(zombieModel);
	setArmorModels(zombieArmor1, zombieArmor2);
}

void ZombieRenderer::updateModels(Zombie &zombie)
{
	if (zombie.isVillager())
	{
		setModel(villagerModel);
		setArmorModels(villagerArmor1, villagerArmor2);
	}
	else
	{
		setModel(zombieModel);
		setArmorModels(zombieArmor1, zombieArmor2);
	}
}

void ZombieRenderer::render(Entity &entity, double x, double y, double z, float rot, float a)
{
	if (auto *zombie = dynamic_cast<Zombie *>(&entity))
		updateModels(*zombie);
	HumanoidMobRenderer::render(entity, x, y, z, rot, a);
}

void ZombieRenderer::setupRotations(Mob &mob, float bob, float bodyRot, float a)
{
	auto *zombie = dynamic_cast<Zombie *>(&mob);
	if (zombie != nullptr && zombie->isConverting())
		bodyRot += static_cast<float>(std::cos(mob.tickCount * 3.25) * Mth::PI * 0.25);
	HumanoidMobRenderer::setupRotations(mob, bob, bodyRot, a);
}
