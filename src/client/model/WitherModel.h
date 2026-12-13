#pragma once

#include "client/model/Model.h"
#include "client/model/ModelPart.h"

class Wither;

// 1.5.2 WitherModel (64x64): spine, ribs and three skulls
class WitherModel : public Model
{
public:
	ModelPart shoulders;
	ModelPart ribcage;
	ModelPart tail;
	ModelPart heads[3];

	WitherModel();
	void prepare(Wither &wither);
	void render(float time, float r, float bob, float yRot, float xRot, float scale) override;
	void setupAnim(float time, float r, float bob, float yRot, float xRot, float scale) override;
};
