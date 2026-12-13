#pragma once

#include "client/model/Cube.h"
#include "client/model/Model.h"
#include "client/model/ModelPart.h"

class Ocelot;

// 1.5.2 OcelotModel: sneaking, sprinting, sitting and plain walking poses
class OcelotModel : public Model
{
public:
	Cube backLegL = Cube(8, 13);
	Cube backLegR = Cube(8, 13);
	Cube frontLegL = Cube(40, 0);
	Cube frontLegR = Cube(40, 0);
	Cube tail1 = Cube(0, 15);
	Cube tail2 = Cube(4, 15);
	ModelPart head;
	Cube body = Cube(20, 0);

private:
	int_t state = 1;

public:
	OcelotModel();
	void prepare(Ocelot &ocelot, float time, float speed, float a);
	void render(float time, float r, float bob, float yRot, float xRot, float scale) override;
	void setupAnim(float time, float r, float bob, float yRot, float xRot, float scale) override;
};
