#pragma once

#include "client/renderer/entity/HumanoidMobRenderer.h"

class Zombie;

// 1.5.2 ZombieRenderer: swaps to the zombie villager models, shakes while being cured
class ZombieRenderer : public HumanoidMobRenderer
{
	std::shared_ptr<HumanoidModel> zombieModel;
	std::shared_ptr<HumanoidModel> zombieArmor1;
	std::shared_ptr<HumanoidModel> zombieArmor2;
	std::shared_ptr<HumanoidModel> villagerModel;
	std::shared_ptr<HumanoidModel> villagerArmor1;
	std::shared_ptr<HumanoidModel> villagerArmor2;

	void updateModels(Zombie &zombie);

public:
	explicit ZombieRenderer(EntityRenderDispatcher &dispatcher);
	void render(Entity &entity, double x, double y, double z, float rot, float a) override;

protected:
	void setupRotations(Mob &mob, float bob, float bodyRot, float a) override;
};
