#include "client/model/OcelotModel.h"

#include "OpenGL.h"
#include "util/Mth.h"
#include "world/entity/animal/Ocelot.h"

OcelotModel::OcelotModel()
{
	head.addBox(0, 0, -2.5f, -2.0f, -3.0f, 5, 4, 5);
	head.addBox(0, 24, -1.5f, 0.0f, -4.0f, 3, 2, 2);
	head.addBox(0, 10, -2.0f, -3.0f, 0.0f, 1, 1, 2);
	head.addBox(6, 10, 1.0f, -3.0f, 0.0f, 1, 1, 2);
	head.setPos(0.0f, 15.0f, -9.0f);
	body.addBox(-2.0f, 3.0f, -8.0f, 4, 16, 6, 0.0f);
	body.setPos(0.0f, 12.0f, -10.0f);
	tail1.addBox(-0.5f, 0.0f, 0.0f, 1, 8, 1);
	tail1.xRot = 0.9f;
	tail1.setPos(0.0f, 15.0f, 8.0f);
	tail2.addBox(-0.5f, 0.0f, 0.0f, 1, 8, 1);
	tail2.setPos(0.0f, 20.0f, 14.0f);
	backLegL.addBox(-1.0f, 0.0f, 1.0f, 2, 6, 2);
	backLegL.setPos(1.1f, 18.0f, 5.0f);
	backLegR.addBox(-1.0f, 0.0f, 1.0f, 2, 6, 2);
	backLegR.setPos(-1.1f, 18.0f, 5.0f);
	frontLegL.addBox(-1.0f, 0.0f, 0.0f, 2, 10, 2);
	frontLegL.setPos(1.2f, 13.8f, -5.0f);
	frontLegR.addBox(-1.0f, 0.0f, 0.0f, 2, 10, 2);
	frontLegR.setPos(-1.2f, 13.8f, -5.0f);
}

void OcelotModel::render(float time, float r, float bob, float yRot, float xRot, float scale)
{
	setupAnim(time, r, bob, yRot, xRot, scale);
	if (young)
	{
		float s = 2.0f;
		glPushMatrix();
		glScalef(1.5f / s, 1.5f / s, 1.5f / s);
		glTranslatef(0.0f, 10.0f * scale, 4.0f * scale);
		head.render(scale);
		glPopMatrix();
		glPushMatrix();
		glScalef(1.0f / s, 1.0f / s, 1.0f / s);
		glTranslatef(0.0f, 24.0f * scale, 0.0f);
		body.render(scale);
		backLegL.render(scale);
		backLegR.render(scale);
		frontLegL.render(scale);
		frontLegR.render(scale);
		tail1.render(scale);
		tail2.render(scale);
		glPopMatrix();
		return;
	}
	head.render(scale);
	body.render(scale);
	tail1.render(scale);
	tail2.render(scale);
	backLegL.render(scale);
	backLegR.render(scale);
	frontLegL.render(scale);
	frontLegR.render(scale);
}

void OcelotModel::setupAnim(float time, float r, float bob, float yRot, float xRot, float scale)
{
	(void)bob;
	(void)scale;
	head.xRot = xRot / Mth::RADDEG;
	head.yRot = yRot / Mth::RADDEG;
	if (state == 3)
		return;
	body.xRot = Mth::PI / 2.0f;
	if (state == 2)
	{
		backLegL.xRot = Mth::cos(time * 0.6662f) * 1.0f * r;
		backLegR.xRot = Mth::cos(time * 0.6662f + 0.3f) * 1.0f * r;
		frontLegL.xRot = Mth::cos(time * 0.6662f + Mth::PI + 0.3f) * 1.0f * r;
		frontLegR.xRot = Mth::cos(time * 0.6662f + Mth::PI) * 1.0f * r;
		tail2.xRot = 1.7278761f + Mth::PI / 10.0f * Mth::cos(time) * r;
	}
	else
	{
		backLegL.xRot = Mth::cos(time * 0.6662f) * 1.0f * r;
		backLegR.xRot = Mth::cos(time * 0.6662f + Mth::PI) * 1.0f * r;
		frontLegL.xRot = Mth::cos(time * 0.6662f + Mth::PI) * 1.0f * r;
		frontLegR.xRot = Mth::cos(time * 0.6662f) * 1.0f * r;
		if (state == 1)
			tail2.xRot = 1.7278761f + Mth::PI / 4.0f * Mth::cos(time) * r;
		else
			tail2.xRot = 1.7278761f + 0.47123894f * Mth::cos(time) * r;
	}
}

void OcelotModel::prepare(Ocelot &ocelot, float time, float speed, float a)
{
	(void)time;
	(void)speed;
	(void)a;
	body.y = 12.0f;
	body.z = -10.0f;
	head.y = 15.0f;
	head.z = -9.0f;
	tail1.y = 15.0f;
	tail1.z = 8.0f;
	tail2.y = 20.0f;
	tail2.z = 14.0f;
	frontLegL.y = frontLegR.y = 13.8f;
	frontLegL.z = frontLegR.z = -5.0f;
	backLegL.y = backLegR.y = 18.0f;
	backLegL.z = backLegR.z = 5.0f;
	tail1.xRot = 0.9f;
	if (ocelot.isSneaking())
	{
		body.y += 1.0f;
		head.y += 2.0f;
		tail1.y += 1.0f;
		tail2.y += -4.0f;
		tail2.z += 2.0f;
		tail1.xRot = Mth::PI / 2.0f;
		tail2.xRot = Mth::PI / 2.0f;
		state = 0;
	}
	else if (ocelot.isSprinting)
	{
		tail2.y = tail1.y;
		tail2.z += 2.0f;
		tail1.xRot = Mth::PI / 2.0f;
		tail2.xRot = Mth::PI / 2.0f;
		state = 2;
	}
	else if (ocelot.isSitting())
	{
		body.xRot = Mth::PI / 4.0f;
		body.y += -4.0f;
		body.z += 5.0f;
		head.y += -3.3f;
		head.z += 1.0f;
		tail1.y += 8.0f;
		tail1.z += -2.0f;
		tail2.y += 2.0f;
		tail2.z += -0.8f;
		tail1.xRot = 1.7278761f;
		tail2.xRot = 2.670354f;
		frontLegL.xRot = frontLegR.xRot = -Mth::PI / 20.0f;
		frontLegL.y = frontLegR.y = 15.8f;
		frontLegL.z = frontLegR.z = -7.0f;
		backLegL.xRot = backLegR.xRot = -Mth::PI / 2.0f;
		backLegL.y = backLegR.y = 21.0f;
		backLegL.z = backLegR.z = 1.0f;
		state = 3;
	}
	else
		state = 1;
}
