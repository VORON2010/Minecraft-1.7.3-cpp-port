#pragma once

#include "client/renderer/entity/MobRenderer.h"

class HumanoidModel;

// 1.5.2 UndeadMobRenderer: humanoid mobs show their armour, a pumpkin or skull on the head and the held item
class HumanoidMobRenderer : public MobRenderer
{
private:
	std::shared_ptr<HumanoidModel> humanoidModel;
	std::shared_ptr<HumanoidModel> armorParts1;
	std::shared_ptr<HumanoidModel> armorParts2;
	bool zombieArms = false;
	bool hasHeldItem = false;

public:
	HumanoidMobRenderer(EntityRenderDispatcher &entityRenderDispatcher, bool zombieArms, bool hasHeldItem);

public:
	void additionalRendering(Mob &mob, float a) override;
	void prepareModel(Mob &mob, float time, float speed, float a) override;
	void setModel(const std::shared_ptr<Model> &model);

protected:
	// 1.5.2 UndeadMobRenderer.glTranslate: where a sword sits in the hand
	virtual void translateHeldTool() const;
	std::shared_ptr<HumanoidModel> &getHumanoidModel() { return humanoidModel; }
	std::shared_ptr<HumanoidModel> &getArmorOuter() { return armorParts1; }
	std::shared_ptr<HumanoidModel> &getArmorInner() { return armorParts2; }

	void setArmorModels(const std::shared_ptr<HumanoidModel> &outer, const std::shared_ptr<HumanoidModel> &inner)
	{
		armorParts1 = outer;
		armorParts2 = inner;
	}

	int_t prepareArmorFlags(Mob &mob, int_t layer, float a) override;
	void renderArmorPiece(Mob &mob, int_t layer, float a) override;
};
