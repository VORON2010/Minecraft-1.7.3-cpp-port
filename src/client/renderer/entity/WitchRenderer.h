#pragma once

#include "client/renderer/entity/MobRenderer.h"

class WitchModel;

// 1.5.2 WitchRenderer: the held potion sits under her nose
class WitchRenderer : public MobRenderer
{
	std::shared_ptr<WitchModel> witchModel;

public:
	explicit WitchRenderer(EntityRenderDispatcher &dispatcher);

protected:
	void prepareModel(Mob &mob, float time, float speed, float a) override;
	void additionalRendering(Mob &mob, float a) override;
	void scale(Mob &mob, float a) override;
};
