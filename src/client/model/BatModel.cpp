#include "client/model/BatModel.h"

#include "util/Mth.h"

BatModel::BatModel()
{
	for (ModelPart *part : {&head, &rightEar, &leftEar, &body, &rightWing, &leftWing, &rightWingTip, &leftWingTip})
		part->setTexSize(64, 64);
	head.addBox(0, 0, -3.0f, -3.0f, -3.0f, 6, 6, 6);
	rightEar.addBox(24, 0, -4.0f, -6.0f, -2.0f, 3, 4, 1);
	head.addChild(rightEar);
	leftEar.mirror = true;
	leftEar.addBox(24, 0, 1.0f, -6.0f, -2.0f, 3, 4, 1);
	head.addChild(leftEar);
	body.addBox(0, 16, -3.0f, 4.0f, -3.0f, 6, 12, 6);
	body.addBox(0, 34, -5.0f, 16.0f, 0.0f, 10, 6, 1);
	rightWing.addBox(42, 0, -12.0f, 1.0f, 1.5f, 10, 16, 1);
	rightWingTip.setPos(-12.0f, 1.0f, 1.5f);
	rightWingTip.addBox(24, 16, -8.0f, 1.0f, 0.0f, 8, 12, 1);
	leftWing.mirror = true;
	leftWing.addBox(42, 0, 2.0f, 1.0f, 1.5f, 10, 16, 1);
	leftWingTip.mirror = true;
	leftWingTip.setPos(12.0f, 1.0f, 1.5f);
	leftWingTip.addBox(24, 16, 0.0f, 1.0f, 0.0f, 8, 12, 1);
	body.addChild(rightWing);
	body.addChild(leftWing);
	rightWing.addChild(rightWingTip);
	leftWing.addChild(leftWingTip);
}

void BatModel::render(float time, float r, float bob, float yRot, float xRot, float scale)
{
	setupAnim(time, r, bob, yRot, xRot, scale);
	head.render(scale);
	body.render(scale);
}

void BatModel::setupAnim(float time, float r, float bob, float yRot, float xRot, float scale)
{
	(void)time;
	(void)r;
	(void)scale;
	if (resting)
	{
		head.xRot = xRot / Mth::RADDEG;
		head.yRot = Mth::PI - yRot / Mth::RADDEG;
		head.zRot = Mth::PI;
		head.setPos(0.0f, -2.0f, 0.0f);
		rightWing.setPos(-3.0f, 0.0f, 3.0f);
		leftWing.setPos(3.0f, 0.0f, 3.0f);
		body.xRot = Mth::PI;
		rightWing.xRot = -Mth::PI / 20.0f;
		rightWing.yRot = -Mth::PI * 2.0f / 5.0f;
		rightWingTip.yRot = -1.7278761f;
		leftWing.xRot = rightWing.xRot;
		leftWing.yRot = -rightWing.yRot;
		leftWingTip.yRot = -rightWingTip.yRot;
	}
	else
	{
		head.xRot = xRot / Mth::RADDEG;
		head.yRot = yRot / Mth::RADDEG;
		head.zRot = 0.0f;
		head.setPos(0.0f, 0.0f, 0.0f);
		rightWing.setPos(0.0f, 0.0f, 0.0f);
		leftWing.setPos(0.0f, 0.0f, 0.0f);
		body.xRot = Mth::PI / 4.0f + Mth::cos(bob * 0.1f) * 0.15f;
		body.yRot = 0.0f;
		rightWing.yRot = Mth::cos(bob * 1.3f) * Mth::PI * 0.25f;
		leftWing.yRot = -rightWing.yRot;
		rightWingTip.yRot = rightWing.yRot * 0.5f;
		leftWingTip.yRot = -rightWing.yRot * 0.5f;
	}
}
