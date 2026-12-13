#include "client/renderer/entity/SkeletonRenderer.h"

#include "client/model/HumanoidModel.h"
#include "client/model/SkeletonModel.h"
#include "world/entity/monster/Skeleton.h"

#include "OpenGL.h"

SkeletonRenderer::SkeletonRenderer(EntityRenderDispatcher &dispatcher) : HumanoidMobRenderer(dispatcher, true, false)
{
	setModel(std::make_shared<SkeletonModel>());
	setArmorModels(std::make_shared<SkeletonModel>(1.0f), std::make_shared<SkeletonModel>(0.5f));
}

void SkeletonRenderer::render(Entity &entity, double x, double y, double z, float rot, float a)
{
	HumanoidMobRenderer::render(entity, x, y, z, rot, a);
	getHumanoidModel()->aimingBow = getArmorOuter()->aimingBow = getArmorInner()->aimingBow = false;
}

void SkeletonRenderer::scale(Mob &mob, float a)
{
	(void)a;
	Skeleton *skeleton = dynamic_cast<Skeleton *>(&mob);
	if (skeleton != nullptr && skeleton->getSkeletonType() == 1)
		glScalef(1.2f, 1.2f, 1.2f);
}

void SkeletonRenderer::prepareModel(Mob &mob, float time, float speed, float a)
{
	HumanoidMobRenderer::prepareModel(mob, time, speed, a);
	// 1.5.2 SkeletonModel.prepare
	Skeleton *skeleton = dynamic_cast<Skeleton *>(&mob);
	bool aiming = skeleton != nullptr && skeleton->getSkeletonType() == 1;
	getHumanoidModel()->aimingBow = getArmorOuter()->aimingBow = getArmorInner()->aimingBow = aiming;
}

void SkeletonRenderer::translateHeldTool() const
{
	glTranslatef(0.09375f, 0.1875f, 0.0f);
}
