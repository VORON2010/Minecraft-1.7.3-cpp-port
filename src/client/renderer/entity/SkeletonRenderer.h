#pragma once

#include "client/renderer/entity/HumanoidMobRenderer.h"

// 1.5.2 SkeletonRenderer: the wither skeleton is drawn 1.2 times larger
class SkeletonRenderer : public HumanoidMobRenderer
{
public:
	explicit SkeletonRenderer(EntityRenderDispatcher &dispatcher);
	void render(Entity &entity, double x, double y, double z, float rot, float a) override;

protected:
	void scale(Mob &mob, float a) override;
	void prepareModel(Mob &mob, float time, float speed, float a) override;
	void translateHeldTool() const override;
};
