#pragma once

#include "client/model/Model.h"
#include "client/model/ModelPart.h"

class Mob;

// 1.5.2 WitchModel: the villager model (64x128) with a mole on the nose and a bent hat
class WitchModel : public Model
{
public:
	ModelPart head;
	ModelPart nose;
	ModelPart mole;
	ModelPart hat;
	ModelPart hatMiddle;
	ModelPart hatTop;
	ModelPart hatTip;
	ModelPart body;
	ModelPart arms;
	ModelPart rightLeg;
	ModelPart leftLeg;
	bool itemInHand = false;
	int_t entityId = 0;
	int_t tickCount = 0;

	explicit WitchModel(float g = 0.0f);
	void render(float time, float r, float bob, float yRot, float xRot, float scale) override;
	void setupAnim(float time, float r, float bob, float yRot, float xRot, float scale) override;
};
