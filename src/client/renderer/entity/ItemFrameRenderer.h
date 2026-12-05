#pragma once

#include "client/renderer/TileRenderer.h"
#include "client/renderer/entity/EntityRenderer.h"

class ItemFrame;

// 1.4.7 ItemFrameRenderer: planks border, leather back, the item on top
class ItemFrameRenderer : public EntityRenderer
{
private:
	TileRenderer tileRenderer;

	void renderBox(double x0, double y0, double z0, double x1, double y1, double z1, int_t tex);
	void renderFrame(ItemFrame &frame);
	void renderItem(ItemFrame &frame);

public:
	explicit ItemFrameRenderer(EntityRenderDispatcher &entityRenderDispatcher) : EntityRenderer(entityRenderDispatcher) {}

	void render(Entity &entity, double x, double y, double z, float rot, float a) override;
};
