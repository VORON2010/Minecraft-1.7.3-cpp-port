#pragma once

#include "client/renderer/entity/EntityRenderer.h"

#include "client/model/Model.h"

#include "world/entity/Mob.h"

class MobRenderer : public EntityRenderer
{
private:
	static constexpr int_t MAX_ARMOR_LAYERS = 4;

protected:
	std::shared_ptr<Model> model;
	std::shared_ptr<Model> armor;

public:
	MobRenderer(EntityRenderDispatcher &entityRenderDispatcher, const std::shared_ptr<Model> &model, float shadow);

	void setArmor(const std::shared_ptr<Model> &armor);
	void setModel(const std::shared_ptr<Model> &model);

	void render(Entity &entity, double x, double y, double z, float rot, float a) override;

protected:
	virtual void setupRotations(Mob &mob, float bob, float bodyRot, float a);
	float getAttackAnim(Mob &mob, float a);
	virtual float getBob(Mob &mob, float a);

	virtual void additionalRendering(Mob &mob, float a);
	virtual void prepareModel(Mob &mob, float time, float speed, float a);

	virtual bool prepareArmor(Mob &mob, int_t layer, float a);
	// 1.5.2 MobRenderer.bindTexture(mob, layer): above 0 draws the layer,
	// (flags & 240) == 16 adds a second pass after renderArmorPiece, (flags & 15) == 15 adds the glint
	virtual int_t prepareArmorFlags(Mob &mob, int_t layer, float a) { return prepareArmor(mob, layer, a) ? 1 : -1; }
	virtual void renderArmorPiece(Mob &mob, int_t layer, float a) { (void)mob; (void)layer; (void)a; }
	virtual bool prepareArmorOverlay(Mob &mob, int_t layer, float a);
	virtual float getFlipDegrees(Mob &mob);
	virtual int_t getOverlayColor(Mob &mob, float br, float b);
	virtual void scale(Mob &mob, float a);
};
