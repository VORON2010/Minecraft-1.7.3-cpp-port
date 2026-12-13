#include "client/model/WitchModel.h"

#include "util/Mth.h"

WitchModel::WitchModel(float g)
{
	for (ModelPart *part : {&head, &nose, &mole, &hat, &hatMiddle, &hatTop, &hatTip, &body, &arms, &rightLeg, &leftLeg})
		part->setTexSize(64, 128);
	head.setPos(0.0f, 0.0f, 0.0f);
	head.addBox(0, 0, -4.0f, -10.0f, -4.0f, 8, 10, 8, g);
	nose.setPos(0.0f, -2.0f, 0.0f);
	nose.addBox(24, 0, -1.0f, -1.0f, -6.0f, 2, 4, 2, g);
	head.addChild(nose);
	body.setPos(0.0f, 0.0f, 0.0f);
	body.addBox(16, 20, -4.0f, 0.0f, -3.0f, 8, 12, 6, g);
	body.addBox(0, 38, -4.0f, 0.0f, -3.0f, 8, 18, 6, g + 0.5f);
	arms.setPos(0.0f, 2.0f, 0.0f);
	arms.addBox(44, 22, -8.0f, -2.0f, -2.0f, 4, 8, 4, g);
	arms.addBox(44, 22, 4.0f, -2.0f, -2.0f, 4, 8, 4, g);
	arms.addBox(40, 38, -4.0f, 2.0f, -2.0f, 8, 4, 4, g);
	rightLeg.setPos(-2.0f, 12.0f, 0.0f);
	rightLeg.addBox(0, 22, -2.0f, 0.0f, -2.0f, 4, 12, 4, g);
	leftLeg.mirror = true;
	leftLeg.setPos(2.0f, 12.0f, 0.0f);
	leftLeg.addBox(0, 22, -2.0f, 0.0f, -2.0f, 4, 12, 4, g);

	mole.setPos(0.0f, -2.0f, 0.0f);
	mole.addBox(0, 0, 0.0f, 3.0f, -6.75f, 1, 1, 1, -0.25f);
	nose.addChild(mole);
	hat.setPos(-5.0f, -10.03125f, -5.0f);
	hat.addBox(0, 64, 0.0f, 0.0f, 0.0f, 10, 2, 10);
	head.addChild(hat);
	hatMiddle.setPos(1.75f, -4.0f, 2.0f);
	hatMiddle.addBox(0, 76, 0.0f, 0.0f, 0.0f, 7, 4, 7);
	hatMiddle.xRot = -0.05235988f;
	hatMiddle.zRot = 0.02617994f;
	hat.addChild(hatMiddle);
	hatTop.setPos(1.75f, -4.0f, 2.0f);
	hatTop.addBox(0, 87, 0.0f, 0.0f, 0.0f, 4, 4, 4);
	hatTop.xRot = -0.10471976f;
	hatTop.zRot = 0.05235988f;
	hatMiddle.addChild(hatTop);
	hatTip.setPos(1.75f, -2.0f, 2.0f);
	hatTip.addBox(0, 95, 0.0f, 0.0f, 0.0f, 1, 2, 1, 0.25f);
	hatTip.xRot = -Mth::PI / 15.0f;
	hatTip.zRot = 0.10471976f;
	hatTop.addChild(hatTip);
}

void WitchModel::render(float time, float r, float bob, float yRot, float xRot, float scale)
{
	setupAnim(time, r, bob, yRot, xRot, scale);
	head.render(scale);
	body.render(scale);
	rightLeg.render(scale);
	leftLeg.render(scale);
	arms.render(scale);
}

void WitchModel::setupAnim(float time, float r, float bob, float yRot, float xRot, float scale)
{
	(void)bob;
	(void)scale;
	head.yRot = yRot / Mth::RADDEG;
	head.xRot = xRot / Mth::RADDEG;
	arms.y = 3.0f;
	arms.z = -1.0f;
	arms.xRot = -0.75f;
	rightLeg.xRot = Mth::cos(time * 0.6662f) * 1.4f * r * 0.5f;
	leftLeg.xRot = Mth::cos(time * 0.6662f + Mth::PI) * 1.4f * r * 0.5f;
	rightLeg.yRot = 0.0f;
	leftLeg.yRot = 0.0f;

	// the nose twitches, or tips up when she drinks
	nose.tx = nose.ty = nose.tz = 0.0f;
	float speed = 0.01f * static_cast<float>(entityId % 10);
	nose.xRot = Mth::sin(static_cast<float>(tickCount) * speed) * 4.5f * Mth::PI / 180.0f;
	nose.yRot = 0.0f;
	nose.zRot = Mth::cos(static_cast<float>(tickCount) * speed) * 2.5f * Mth::PI / 180.0f;
	if (itemInHand)
	{
		nose.xRot = -0.9f;
		nose.tz = -0.09375f;
		nose.ty = 0.1875f;
	}
}
