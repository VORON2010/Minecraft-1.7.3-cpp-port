#pragma once

#include "client/renderer/entity/MobRenderer.h"

class BatModel;

// 1.5.2 BatRenderer: a third of the size, bobbing while it flies
class BatRenderer : public MobRenderer
{
	std::shared_ptr<BatModel> batModel;

public:
	explicit BatRenderer(EntityRenderDispatcher &dispatcher);

protected:
	void prepareModel(Mob &mob, float time, float speed, float a) override;
	void scale(Mob &mob, float a) override;
	void setupRotations(Mob &mob, float bob, float bodyRot, float a) override;
};
