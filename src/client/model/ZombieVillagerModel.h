#pragma once

#include "client/model/HumanoidModel.h"

// 1.5.2 ZombieVillagerModel: the villager head with its nose on a zombie body (64x64 texture);
// the armour version keeps a plain head on the 64x32 armour texture
class ZombieVillagerModel : public HumanoidModel
{
	Cube nose = Cube(24, 32);
	bool armorModel;

public:
	ZombieVillagerModel();
	ZombieVillagerModel(float g, float yOffset, bool armorModel);
	void render(float time, float r, float bob, float yRot, float xRot, float scale) override;
};
