#include "client/renderer/entity/OcelotRenderer.h"

#include "OpenGL.h"
#include "client/model/OcelotModel.h"
#include "world/entity/animal/Ocelot.h"

OcelotRenderer::OcelotRenderer(EntityRenderDispatcher &entityRenderDispatcher)
	: MobRenderer(entityRenderDispatcher, std::make_shared<OcelotModel>(), 0.4f)
{
}

void OcelotRenderer::prepareModel(Mob &mobBase, float time, float speed, float a)
{
	if (auto ocelotModel = std::dynamic_pointer_cast<OcelotModel>(model))
		ocelotModel->prepare(static_cast<Ocelot &>(mobBase), time, speed, a);
}

// 1.5.2 OcelotRenderer.applyScale: a tamed cat is smaller
void OcelotRenderer::scale(Mob &mobBase, float a)
{
	MobRenderer::scale(mobBase, a);
	if (static_cast<Ocelot &>(mobBase).isTame())
		glScalef(0.8f, 0.8f, 0.8f);
}
