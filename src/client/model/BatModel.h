#pragma once

#include "client/model/Model.h"
#include "client/model/ModelPart.h"

// 1.5.2 BatModel (64x64): head with ears, body, two-part wings
class BatModel : public Model
{
public:
	ModelPart head;
	ModelPart rightEar;
	ModelPart leftEar;
	ModelPart body;
	ModelPart rightWing;
	ModelPart leftWing;
	ModelPart rightWingTip;
	ModelPart leftWingTip;
	bool resting = false;

	BatModel();
	void render(float time, float r, float bob, float yRot, float xRot, float scale) override;
	void setupAnim(float time, float r, float bob, float yRot, float xRot, float scale) override;
};
