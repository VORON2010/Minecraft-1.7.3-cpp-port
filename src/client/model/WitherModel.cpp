#include "client/model/WitherModel.h"

#include "util/Mth.h"
#include "world/entity/boss/Wither.h"

WitherModel::WitherModel()
{
	for (ModelPart *part : {&shoulders, &ribcage, &tail, &heads[0], &heads[1], &heads[2]})
		part->setTexSize(64, 64);
	shoulders.addBox(0, 16, -10.0f, 3.9f, -0.5f, 20, 3, 3);
	ribcage.setPos(-2.0f, 6.9f, -0.5f);
	ribcage.addBox(0, 22, 0.0f, 0.0f, 0.0f, 3, 10, 3);
	ribcage.addBox(24, 22, -4.0f, 1.5f, 0.5f, 11, 2, 2);
	ribcage.addBox(24, 22, -4.0f, 4.0f, 0.5f, 11, 2, 2);
	ribcage.addBox(24, 22, -4.0f, 6.5f, 0.5f, 11, 2, 2);
	tail.addBox(12, 22, 0.0f, 0.0f, 0.0f, 3, 6, 3);
	heads[0].addBox(0, 0, -4.0f, -4.0f, -4.0f, 8, 8, 8);
	heads[1].addBox(32, 0, -4.0f, -4.0f, -4.0f, 6, 6, 6);
	heads[1].x = -8.0f;
	heads[1].y = 4.0f;
	heads[2].addBox(32, 0, -4.0f, -4.0f, -4.0f, 6, 6, 6);
	heads[2].x = 10.0f;
	heads[2].y = 4.0f;
}

void WitherModel::prepare(Wither &wither)
{
	for (int_t i = 1; i < 3; ++i)
	{
		heads[i].yRot = (wither.getHeadYRot(i - 1) - wither.yBodyRot) / Mth::RADDEG;
		heads[i].xRot = wither.getHeadXRot(i - 1) / Mth::RADDEG;
	}
}

void WitherModel::render(float time, float r, float bob, float yRot, float xRot, float scale)
{
	setupAnim(time, r, bob, yRot, xRot, scale);
	for (ModelPart &head : heads)
		head.render(scale);
	shoulders.render(scale);
	ribcage.render(scale);
	tail.render(scale);
}

void WitherModel::setupAnim(float time, float r, float bob, float yRot, float xRot, float scale)
{
	(void)time;
	(void)r;
	(void)scale;
	float wave = Mth::cos(bob * 0.1f);
	ribcage.xRot = (0.065f + 0.05f * wave) * Mth::PI;
	tail.setPos(-2.0f, 6.9f + Mth::cos(ribcage.xRot) * 10.0f, -0.5f + Mth::sin(ribcage.xRot) * 10.0f);
	tail.xRot = (0.265f + 0.1f * wave) * Mth::PI;
	heads[0].yRot = yRot / Mth::RADDEG;
	heads[0].xRot = xRot / Mth::RADDEG;
}
