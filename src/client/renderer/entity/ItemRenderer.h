#pragma once

#include "client/renderer/entity/EntityRenderer.h"
#include "java/Random.h"

class Font;
class Textures;
class ItemInstance;

class EntityItem;

class ItemRenderer : public EntityRenderer
{
public:
	bool renderWithColor = true;
	// 1.5.2: set by the item frame, keeps the item still and facing out
	static bool forceRotation;

	ItemRenderer(EntityRenderDispatcher &entityRenderDispatcher);

	void render(Entity &entity, double x, double y, double z, float rot, float a) override;
	void renderGuiItem(Font &font, Textures &textures, ItemInstance &item, int_t x, int_t y);
	void renderGuiItemDecorations(Font &font, Textures &textures, ItemInstance &item, int_t x, int_t y);

private:
	TileRenderer tileRenderer;
	Random random;

	void blit(int_t x, int_t y, int_t sx, int_t sy, int_t w, int_t h);
	void renderSprite(EntityItem &itemEntity, int_t icon, int_t count, float a, float r, float g, float b);
	void renderGuiFoil(Textures &textures, int_t x, int_t y);
};
