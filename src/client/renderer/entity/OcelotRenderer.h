#pragma once

#include "client/renderer/entity/MobRenderer.h"

class OcelotRenderer : public MobRenderer
{
public:
	explicit OcelotRenderer(EntityRenderDispatcher &entityRenderDispatcher);

protected:
	void prepareModel(Mob &mob, float time, float speed, float a) override;
	void scale(Mob &mob, float a) override;
};
