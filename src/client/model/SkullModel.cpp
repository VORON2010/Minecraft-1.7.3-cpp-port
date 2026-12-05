#include "client/model/SkullModel.h"

#include "OpenGL.h"
#include "client/renderer/Textures.h"
#include "util/Mth.h"
#include "world/level/tile/entity/SkullTileEntity.h"

SkullModel::SkullModel(int_t u, int_t v, int_t texW, int_t texH)
{
	skull.setTexSize(texW, texH);
	skull.addBox(u, v, -4.0f, -8.0f, -4.0f, 8, 8, 8);
	skull.setPos(0.0f, 0.0f, 0.0f);
}

void SkullModel::render(float yaw, float pitch, float scale)
{
	skull.yRot = yaw / (180.0f / Mth::PI);
	skull.xRot = pitch / (180.0f / Mth::PI);
	skull.render(scale);
}

namespace SkullRenderer
{

void render(float x, float y, float z, int_t data, float rotation, int_t skullType, const jstring &name, Textures &textures)
{
	static SkullModel model(0, 0, 64, 32);
	static SkullModel humanoidModel(0, 0, 64, 64);
	(void)name;

	SkullModel *used = &model;
	const char16_t *texture = u"/mob/skeleton.png";
	switch (skullType)
	{
	case 1: texture = u"/mob/skeleton_wither.png"; break;
	case 2: texture = u"/mob/zombie.png"; used = &humanoidModel; break;
	case 3: texture = u"/mob/char.png"; break;
	case 4: texture = u"/mob/creeper.png"; break;
	default: break;
	}
	glBindTexture(GL_TEXTURE_2D, textures.loadTexture(texture));

	glPushMatrix();
	glDisable(GL_CULL_FACE);
	if (data != 1)
	{
		switch (data)
		{
		case 2:
			glTranslatef(x + 0.5f, y + 0.25f, z + 0.74f);
			break;
		case 3:
			glTranslatef(x + 0.5f, y + 0.25f, z + 0.26f);
			rotation = 180.0f;
			break;
		case 4:
			glTranslatef(x + 0.74f, y + 0.25f, z + 0.5f);
			rotation = 270.0f;
			break;
		default:
			glTranslatef(x + 0.26f, y + 0.25f, z + 0.5f);
			rotation = 90.0f;
			break;
		}
	}
	else
		glTranslatef(x + 0.5f, y, z + 0.5f);

	glEnable(GL_RESCALE_NORMAL);
	glScalef(-1.0f, -1.0f, 1.0f);
	glEnable(GL_ALPHA_TEST);
	used->render(rotation, 0.0f, 0.0625f);
	glPopMatrix();
	glEnable(GL_CULL_FACE);
}

void render(SkullTileEntity &skull, int_t data, double x, double y, double z, Textures &textures)
{
	render(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z), data & 7,
		static_cast<float>(skull.getRotation() * 360) / 16.0f, skull.getSkullType(), skull.getExtraType(), textures);
}

}
