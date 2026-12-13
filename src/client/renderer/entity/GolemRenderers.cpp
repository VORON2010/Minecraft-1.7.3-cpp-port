#include "client/renderer/entity/GolemRenderers.h"

#include <cmath>

#include "client/model/QuadrupedModel.h"
#include "world/entity/animal/IronGolem.h"
#include "pc/OpenGL.h"
#include "util/Mth.h"
#include "world/entity/Mob.h"
#include "world/level/tile/MushroomTile.h"
#include "world/level/tile/PumpkinTile.h"
#include "world/level/tile/Tile.h"

SnowManModel::SnowManModel()
{
	float yOffs = 4.0f;
	float g = -0.5f;
	for (Cube *c : {&head, &rightArm, &leftArm, &top, &bottom})
		c->setTexSize(64, 64);
	head.addBox(-4.0f, -8.0f, -4.0f, 8, 8, 8, g);
	head.setPos(0.0f, yOffs, 0.0f);
	rightArm.addBox(-1.0f, 0.0f, -1.0f, 12, 2, 2, g);
	rightArm.setPos(0.0f, yOffs + 9.0f - 7.0f, 0.0f);
	leftArm.addBox(-1.0f, 0.0f, -1.0f, 12, 2, 2, g);
	leftArm.setPos(0.0f, yOffs + 9.0f - 7.0f, 0.0f);
	top.addBox(-5.0f, -10.0f, -5.0f, 10, 10, 10, g);
	top.setPos(0.0f, yOffs + 9.0f, 0.0f);
	bottom.addBox(-6.0f, -12.0f, -6.0f, 12, 12, 12, g);
	bottom.setPos(0.0f, yOffs + 20.0f, 0.0f);
}

void SnowManModel::setupAnim(float time, float r, float bob, float yRot, float xRot, float scale)
{
	(void)time; (void)r; (void)bob; (void)scale;
	head.yRot = yRot / Mth::RADDEG;
	head.xRot = xRot / Mth::RADDEG;
	top.yRot = yRot / Mth::RADDEG * 0.25f;
	float s = Mth::sin(top.yRot);
	float c = Mth::cos(top.yRot);
	rightArm.zRot = 1.0f;
	leftArm.zRot = -1.0f;
	rightArm.yRot = 0.0f + top.yRot;
	leftArm.yRot = Mth::PI + top.yRot;
	rightArm.x = c * 5.0f;
	rightArm.z = -s * 5.0f;
	leftArm.x = -c * 5.0f;
	leftArm.z = s * 5.0f;
}

void SnowManModel::render(float time, float r, float bob, float yRot, float xRot, float scale)
{
	setupAnim(time, r, bob, yRot, xRot, scale);
	top.render(scale);
	bottom.render(scale);
	head.render(scale);
	rightArm.render(scale);
	leftArm.render(scale);
}

SnowManRenderer::SnowManRenderer(EntityRenderDispatcher &dispatcher)
	: MobRenderer(dispatcher, std::make_shared<SnowManModel>(), 0.5f)
{
	golemModel = std::static_pointer_cast<SnowManModel>(model);
}

void SnowManRenderer::additionalRendering(Mob &mob, float a)
{
	(void)mob;
	(void)a;
	// 1.0: a pumpkin block on the head, rendered like a held block
	glPushMatrix();
	golemModel->head.translateTo(0.0625f);
	float s = 0.625f;
	glTranslatef(0.0f, -0.34375f, 0.0f);
	glRotatef(180.0f, 0.0f, 1.0f, 0.0f);
	glScalef(s, -s, s);
	bindTexture(u"/terrain.png");
	blockRenderer.renderTile(Tile::pumpkin, 0);
	glPopMatrix();
}

MushroomCowRenderer::MushroomCowRenderer(EntityRenderDispatcher &dispatcher, const std::shared_ptr<Model> &cow)
	: MobRenderer(dispatcher, cow, 0.7f), cowModel(cow)
{
}

void MushroomCowRenderer::additionalRendering(Mob &mob, float a)
{
	MobRenderer::additionalRendering(mob, a);
	if (mob.isBaby())
		return;
	bindTexture(u"/terrain.png");
	glEnable(GL_CULL_FACE);
	glPushMatrix();
	glScalef(1.0f, -1.0f, 1.0f);
	glTranslatef(0.2f, 0.4f, 0.5f);
	glRotatef(42.0f, 0.0f, 1.0f, 0.0f);
	blockRenderer.renderTile(Tile::redMushroom, 0);
	glTranslatef(0.1f, 0.0f, -0.6f);
	glRotatef(42.0f, 0.0f, 1.0f, 0.0f);
	blockRenderer.renderTile(Tile::redMushroom, 0);
	glPopMatrix();
	glPushMatrix();
	static_cast<QuadrupedModel &>(*cowModel).head.translateTo(0.0625f);
	glScalef(1.0f, -1.0f, 1.0f);
	glTranslatef(0.0f, 0.75f, -0.2f);
	glRotatef(12.0f, 0.0f, 1.0f, 0.0f);
	blockRenderer.renderTile(Tile::redMushroom, 0);
	glPopMatrix();
	glDisable(GL_CULL_FACE);
}

namespace
{
	// 1.5.2 IronGolemModel.getRotation: a triangle wave in [-1, 1]
	float triangleWave(float value, float period)
	{
		return (Mth::abs(std::fmod(value, period) - period * 0.5f) - period * 0.25f) / (period * 0.25f);
	}
}

IronGolemModel::IronGolemModel()
{
	const float offset = -7.0f;
	for (ModelPart *part : {&head, &body, &rightArm, &leftArm, &rightLeg, &leftLeg})
		part->setTexSize(128, 128);
	head.setPos(0.0f, offset, -2.0f);
	head.addBox(0, 0, -4.0f, -12.0f, -5.5f, 8, 10, 8);
	head.addBox(24, 0, -1.0f, -5.0f, -7.5f, 2, 4, 2);
	body.setPos(0.0f, offset, 0.0f);
	body.addBox(0, 40, -9.0f, -2.0f, -6.0f, 18, 12, 11);
	body.addBox(0, 70, -4.5f, 10.0f, -3.0f, 9, 5, 6, 0.5f);
	rightArm.setPos(0.0f, -7.0f, 0.0f);
	rightArm.addBox(60, 21, -13.0f, -2.5f, -3.0f, 4, 30, 6);
	leftArm.setPos(0.0f, -7.0f, 0.0f);
	leftArm.addBox(60, 58, 9.0f, -2.5f, -3.0f, 4, 30, 6);
	rightLeg.setPos(-4.0f, 18.0f + offset, 0.0f);
	rightLeg.addBox(37, 0, -3.5f, -3.0f, -3.0f, 6, 16, 5);
	leftLeg.mirror = true;
	leftLeg.setPos(5.0f, 18.0f + offset, 0.0f);
	leftLeg.addBox(60, 0, -3.5f, -3.0f, -3.0f, 6, 16, 5);
}

void IronGolemModel::render(float time, float r, float bob, float yRot, float xRot, float scale)
{
	setupAnim(time, r, bob, yRot, xRot, scale);
	head.render(scale);
	body.render(scale);
	rightLeg.render(scale);
	leftLeg.render(scale);
	rightArm.render(scale);
	leftArm.render(scale);
}

void IronGolemModel::setupAnim(float time, float r, float bob, float yRot, float xRot, float scale)
{
	(void)bob;
	(void)scale;
	head.yRot = yRot / Mth::RADDEG;
	head.xRot = xRot / Mth::RADDEG;
	rightLeg.xRot = -1.5f * triangleWave(time, 13.0f) * r;
	leftLeg.xRot = 1.5f * triangleWave(time, 13.0f) * r;
	rightLeg.yRot = 0.0f;
	leftLeg.yRot = 0.0f;
}

void IronGolemModel::prepare(IronGolem &golem, float time, float speed, float a)
{
	int_t attackTick = golem.getAttackAnimationTick();
	if (attackTick > 0)
	{
		rightArm.xRot = -2.0f + 1.5f * triangleWave(attackTick - a, 10.0f);
		leftArm.xRot = -2.0f + 1.5f * triangleWave(attackTick - a, 10.0f);
		return;
	}
	int_t flowerTick = golem.getOfferFlowerTick();
	if (flowerTick > 0)
	{
		rightArm.xRot = -0.8f + 0.025f * triangleWave(static_cast<float>(flowerTick), 70.0f);
		leftArm.xRot = 0.0f;
	}
	else
	{
		rightArm.xRot = (-0.2f + 1.5f * triangleWave(time, 13.0f)) * speed;
		leftArm.xRot = (-0.2f - 1.5f * triangleWave(time, 13.0f)) * speed;
	}
}

IronGolemRenderer::IronGolemRenderer(EntityRenderDispatcher &dispatcher)
	: MobRenderer(dispatcher, std::make_shared<IronGolemModel>(), 0.5f)
{
	golemModel = std::static_pointer_cast<IronGolemModel>(model);
}

void IronGolemRenderer::setupRotations(Mob &mob, float bob, float bodyRot, float a)
{
	MobRenderer::setupRotations(mob, bob, bodyRot, a);
	if (mob.walkAnimSpeed < 0.01f)
		return;
	float pos = mob.walkAnimPos - mob.walkAnimSpeed * (1.0f - a) + 6.0f;
	glRotatef(6.5f * triangleWave(pos, 13.0f), 0.0f, 0.0f, 1.0f);
}

void IronGolemRenderer::prepareModel(Mob &mob, float time, float speed, float a)
{
	golemModel->prepare(static_cast<IronGolem &>(mob), time, speed, a);
}

void IronGolemRenderer::additionalRendering(Mob &mob, float a)
{
	MobRenderer::additionalRendering(mob, a);
	if (static_cast<IronGolem &>(mob).getOfferFlowerTick() == 0)
		return;
	glEnable(GL_RESCALE_NORMAL);
	glPushMatrix();
	glRotatef(5.0f + 180.0f * golemModel->rightArm.xRot / Mth::PI, 1.0f, 0.0f, 0.0f);
	glTranslatef(-0.6875f, 1.25f, -0.9375f);
	glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
	float s = 0.8f;
	glScalef(s, -s, s);
	float br = mob.getBrightness(a);
	glColor4f(br, br, br, 1.0f);
	bindTexture(u"/terrain.png");
	blockRenderer.renderTile(Tile::rose, 0);
	glPopMatrix();
	glDisable(GL_RESCALE_NORMAL);
}
