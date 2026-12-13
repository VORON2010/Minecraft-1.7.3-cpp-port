#include "client/model/ZombieVillagerModel.h"

#include "OpenGL.h"

ZombieVillagerModel::ZombieVillagerModel() : ZombieVillagerModel(0.0f, 0.0f, false)
{
}

ZombieVillagerModel::ZombieVillagerModel(float g, float yOffset, bool armorModel)
	: HumanoidModel(g, 0.0f, 64, armorModel ? 32 : 64), armorModel(armorModel)
{
	zombieArms = true;
	if (armorModel)
	{
		head = Cube(0, 0);
		head.setTexSize(64, 32);
		head.addBox(-4.0f, -10.0f, -4.0f, 8, 6, 8, g);
	}
	else
	{
		head = Cube(0, 32);
		head.setTexSize(64, 64);
		head.addBox(-4.0f, -10.0f, -4.0f, 8, 10, 8, g);
		nose.setTexSize(64, 64);
		nose.addBox(-1.0f, -3.0f, -6.0f, 2, 4, 2, g);
		nose.setPos(0.0f, yOffset, 0.0f);
	}
	head.setPos(0.0f, yOffset, 0.0f);
}

void ZombieVillagerModel::render(float time, float r, float bob, float yRot, float xRot, float scale)
{
	// the villager head has no hat layer
	hair.visible = false;
	HumanoidModel::render(time, r, bob, yRot, xRot, scale);
	if (armorModel || !head.visible)
		return;
	nose.xRot = head.xRot;
	nose.yRot = head.yRot;
	nose.zRot = head.zRot;
	if (young)
	{
		float s = 2.0f;
		glPushMatrix();
		glScalef(1.5f / s, 1.5f / s, 1.5f / s);
		glTranslatef(0.0f, 16.0f * scale, 0.0f);
		nose.render(scale);
		glPopMatrix();
	}
	else
		nose.render(scale);
}
