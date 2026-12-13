#include "client/renderer/entity/WolfRenderer.h"

#include "OpenGL.h"
#include "client/model/WolfModel.h"
#include "world/entity/animal/Sheep.h"
#include "world/entity/animal/Wolf.h"

// 1.5.2 WolfRenderer: a second wolf model on top draws the wet shading and the collar
WolfRenderer::WolfRenderer(EntityRenderDispatcher &entityRenderDispatcher)
	: MobRenderer(entityRenderDispatcher, std::make_shared<WolfModel>(), 0.5f)
{
	setArmor(std::make_shared<WolfModel>());
}

float WolfRenderer::getBob(Mob &mobBase, float a)
{
	(void)a;
	return static_cast<Wolf &>(mobBase).getTailAngle();
}

void WolfRenderer::prepareModel(Mob &mobBase, float time, float speed, float a)
{
	Wolf &wolf = static_cast<Wolf &>(mobBase);
	if (auto wolfModel = std::dynamic_pointer_cast<WolfModel>(model))
		wolfModel->prepare(wolf, time, speed, a);
	if (auto overlay = std::dynamic_pointer_cast<WolfModel>(armor))
		overlay->prepare(wolf, time, speed, a);
}

int_t WolfRenderer::prepareArmorFlags(Mob &mobBase, int_t layer, float a)
{
	Wolf &wolf = static_cast<Wolf &>(mobBase);
	if (layer == 0 && wolf.wetForShading())
	{
		float shade = wolf.getBrightness(a) * wolf.getWetShade(a);
		bindTexture(wolf.getTexture());
		glColor3f(shade, shade, shade);
		return 1;
	}
	if (layer == 1 && wolf.isTame())
	{
		bindTexture(u"/mob/wolf_collar.png");
		const float *color = Sheep::COLORS[wolf.getCollarColor()];
		glColor3f(color[0], color[1], color[2]);
		return 1;
	}
	return -1;
}
