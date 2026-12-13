#pragma once

#include "client/renderer/entity/EntityRenderer.h"
#include "client/renderer/entity/MobRenderer.h"
#include "client/model/SkullModel.h"

class WitherModel;

// 1.5.2 WitherRenderer: twice the size, grows in while invulnerable, glowing armour at half health
class WitherRenderer : public MobRenderer
{
	std::shared_ptr<WitherModel> witherModel;

public:
	explicit WitherRenderer(EntityRenderDispatcher &dispatcher);
	void render(Entity &entity, double x, double y, double z, float rot, float a) override;

protected:
	void prepareModel(Mob &mob, float time, float speed, float a) override;
	void scale(Mob &mob, float a) override;
	bool prepareArmor(Mob &mob, int_t layer, float a) override;
	bool prepareArmorOverlay(Mob &mob, int_t layer, float a) override;
};

// 1.5.2 WitherSkullRenderer: a wither head flying through the air
class WitherSkullRenderer : public EntityRenderer
{
	SkullModel model = SkullModel(0, 35, 64, 64);

public:
	explicit WitherSkullRenderer(EntityRenderDispatcher &dispatcher);
	void render(Entity &entity, double x, double y, double z, float rot, float a) override;
};
