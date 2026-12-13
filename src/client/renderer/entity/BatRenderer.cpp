#include "client/renderer/entity/BatRenderer.h"

#include "client/model/BatModel.h"
#include "pc/OpenGL.h"
#include "util/Mth.h"
#include "world/entity/ambient/Bat.h"

BatRenderer::BatRenderer(EntityRenderDispatcher &dispatcher)
	: MobRenderer(dispatcher, std::make_shared<BatModel>(), 0.25f)
{
	batModel = std::static_pointer_cast<BatModel>(model);
}

void BatRenderer::prepareModel(Mob &mob, float time, float speed, float a)
{
	MobRenderer::prepareModel(mob, time, speed, a);
	Bat *bat = dynamic_cast<Bat *>(&mob);
	batModel->resting = bat != nullptr && bat->isResting();
}

void BatRenderer::scale(Mob &mob, float a)
{
	(void)mob;
	(void)a;
	glScalef(0.35f, 0.35f, 0.35f);
}

void BatRenderer::setupRotations(Mob &mob, float bob, float bodyRot, float a)
{
	Bat *bat = dynamic_cast<Bat *>(&mob);
	if (bat != nullptr && !bat->isResting())
		glTranslatef(0.0f, Mth::cos(bob * 0.3f) * 0.1f, 0.0f);
	else
		glTranslatef(0.0f, -0.1f, 0.0f);
	MobRenderer::setupRotations(mob, bob, bodyRot, a);
}
