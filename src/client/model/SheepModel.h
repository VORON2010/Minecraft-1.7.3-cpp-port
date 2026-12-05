#pragma once

#include "client/model/QuadrupedModel.h"

class SheepModel : public QuadrupedModel
{
public:
	SheepModel();
	// 1.5.2 prepare(): head height and pitch while the sheep eats grass
	float headXRot = 0.0f;
	void setupAnim(float time, float r, float bob, float yRot, float xRot, float scale) override;
};
