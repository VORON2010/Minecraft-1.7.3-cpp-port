#include "client/renderer/entity/SheepRenderer.h"

#include "OpenGL.h"
#include "client/model/SheepFurModel.h"
#include "client/model/SheepModel.h"
#include "client/renderer/Textures.h"
#include "client/renderer/entity/EntityRenderDispatcher.h"
#include "world/entity/animal/Sheep.h"

static const float (&FLEECE_COLORS)[16][3] = Sheep::COLORS;

SheepRenderer::SheepRenderer(EntityRenderDispatcher &entityRenderDispatcher)
	: MobRenderer(entityRenderDispatcher, std::make_shared<SheepModel>(), 0.7f)
{
	setArmor(std::make_shared<SheepFurModel>());
}

bool SheepRenderer::prepareArmor(Mob &mobBase, int_t layer, float a)
{
	Sheep &sheep = static_cast<Sheep &>(mobBase);
	if (layer != 0 || sheep.isSheared() || entityRenderDispatcher.textures == nullptr)
		return false;
	entityRenderDispatcher.textures->bind(entityRenderDispatcher.textures->loadTexture(u"/mob/sheep_fur.png"));
	float brightness = sheep.getBrightness(a);
	const float *color = FLEECE_COLORS[sheep.getFleeceColor() & 15];
	glColor3f(brightness * color[0], brightness * color[1], brightness * color[2]);
	return true;
}

void SheepRenderer::prepareModel(Mob &mob, float time, float speed, float a)
{
	MobRenderer::prepareModel(mob, time, speed, a);
	Sheep &sheep = static_cast<Sheep &>(mob);
	float y = 6.0f + sheep.getHeadEatPositionScale(a) * 9.0f;
	float xRot = sheep.getHeadEatAngleScale(a);
	if (auto *body = dynamic_cast<SheepModel *>(model.get()))
	{
		body->head.y = y;
		body->headXRot = xRot;
	}
	if (auto *fur = dynamic_cast<SheepFurModel *>(armor.get()))
	{
		fur->head.y = y;
		fur->headXRot = xRot;
	}
}
