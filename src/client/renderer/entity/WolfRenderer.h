#pragma once

#include "client/renderer/entity/MobRenderer.h"

class WolfRenderer : public MobRenderer
{
public:
	WolfRenderer(EntityRenderDispatcher &entityRenderDispatcher);

protected:
	float getBob(Mob &mob, float a) override;
	void prepareModel(Mob &mob, float time, float speed, float a) override;
	int_t prepareArmorFlags(Mob &mob, int_t layer, float a) override;
};
