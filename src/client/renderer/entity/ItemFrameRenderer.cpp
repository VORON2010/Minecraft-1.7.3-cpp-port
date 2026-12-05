#include "client/renderer/entity/ItemFrameRenderer.h"
#include "world/level/tile/WoodTile.h"

#include <memory>

#include "OpenGL.h"
#include "client/renderer/Tesselator.h"
#include "client/renderer/entity/EntityRenderDispatcher.h"
#include "client/renderer/entity/ItemRenderer.h"
#include "world/entity/item/EntityItem.h"
#include "world/entity/item/ItemFrame.h"
#include "world/level/tile/Tile.h"
#include "client/renderer/MapItemRenderer.h"
#include "client/renderer/Textures.h"
#include "util/Mth.h"
#include "world/item/ItemMap.h"
#include "world/item/Items.h"
#include "world/level/MapData.h"

void ItemFrameRenderer::render(Entity &entity, double x, double y, double z, float rot, float a)
{
	(void)rot;
	(void)a;
	ItemFrame &frame = static_cast<ItemFrame &>(entity);
	glPushMatrix();
	float dx = static_cast<float>(frame.x - x) - 0.5f;
	float dy = static_cast<float>(frame.y - y) - 0.5f;
	float dz = static_cast<float>(frame.z - z) - 0.5f;
	int_t bx = frame.blockX + HangingEntity::OFFSET_X[frame.dir];
	int_t by = frame.blockY;
	int_t bz = frame.blockZ + HangingEntity::OFFSET_Z[frame.dir];
	glTranslatef(bx - dx, by - dy, bz - dz);
	renderFrame(frame);
	renderItem(frame);
	glPopMatrix();
}

// BlockRenderer.renderAsItem for a plain cube inside prepareItemFrame bounds
void ItemFrameRenderer::renderBox(double x0, double y0, double z0, double x1, double y1, double z1, int_t tex)
{
	Tile &planks = Tile::wood;
	planks.setShape(static_cast<float>(x0), static_cast<float>(y0), static_cast<float>(z0),
		static_cast<float>(x1), static_cast<float>(y1), static_cast<float>(z1));
	Tesselator &t = Tesselator::instance;
	glTranslatef(-0.5f, -0.5f, -0.5f);
	t.begin();
	t.normal(0.0f, -1.0f, 0.0f);
	tileRenderer.renderFaceUp(planks, 0.0, 0.0, 0.0, tex);
	t.end();
	t.begin();
	t.normal(0.0f, 1.0f, 0.0f);
	tileRenderer.renderFaceDown(planks, 0.0, 0.0, 0.0, tex);
	t.end();
	t.begin();
	t.normal(0.0f, 0.0f, -1.0f);
	tileRenderer.renderNorth(planks, 0.0, 0.0, 0.0, tex);
	t.end();
	t.begin();
	t.normal(0.0f, 0.0f, 1.0f);
	tileRenderer.renderSouth(planks, 0.0, 0.0, 0.0, tex);
	t.end();
	t.begin();
	t.normal(-1.0f, 0.0f, 0.0f);
	tileRenderer.renderWest(planks, 0.0, 0.0, 0.0, tex);
	t.end();
	t.begin();
	t.normal(1.0f, 0.0f, 0.0f);
	tileRenderer.renderEast(planks, 0.0, 0.0, 0.0, tex);
	t.end();
	glTranslatef(0.5f, 0.5f, 0.5f);
	planks.setShape(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);
}

void ItemFrameRenderer::renderFrame(ItemFrame &frame)
{
	glPushMatrix();
	bindTexture(u"/terrain.png");
	glRotatef(frame.yRot, 0.0f, 1.0f, 0.0f);
	const float px = 0.0625f;
	const float size = 0.75f;
	const float half = size / 2.0f;
	// back: 1.4.7 sprite 185
	glPushMatrix();
	renderBox(0.0, 0.5f - half + 0.0625f, 0.5f - half + 0.0625f, px * 0.5f, 0.5f + half - 0.0625f, 0.5f + half - 0.0625f, 185);
	glPopMatrix();
	// border: birch planks, sprite 214
	glPushMatrix();
	renderBox(0.0, 0.5f - half, 0.5f - half, px + 1.0E-4f, px + 0.5f - half, 0.5f + half, 214);
	glPopMatrix();
	glPushMatrix();
	renderBox(0.0, 0.5f + half - px, 0.5f - half, px + 1.0E-4f, 0.5f + half, 0.5f + half, 214);
	glPopMatrix();
	glPushMatrix();
	renderBox(0.0, 0.5f - half, 0.5f - half, px, 0.5f + half, px + 0.5f - half, 214);
	glPopMatrix();
	glPushMatrix();
	renderBox(0.0, 0.5f - half, 0.5f + half - px, px, 0.5f + half, 0.5f + half, 214);
	glPopMatrix();
	glPopMatrix();
}

void ItemFrameRenderer::renderItem(ItemFrame &frame)
{
	if (frame.getItem().isEmpty())
		return;
	EntityItem shown(frame.level, 0.0, 0.0, 0.0, frame.getItem());
	shown.item.stackSize = 1;
	shown.bobOffs = 0.0f;
	glPushMatrix();
	glTranslatef(-0.453125f * HangingEntity::OFFSET_X[frame.dir], -0.18f, -0.453125f * HangingEntity::OFFSET_Z[frame.dir]);
	glRotatef(180.0f + frame.yRot, 0.0f, 1.0f, 0.0f);
	glRotatef(static_cast<float>(-90 * frame.getRotation()), 0.0f, 0.0f, 1.0f);
	switch (frame.getRotation())
	{
	case 1: glTranslatef(-0.16f, -0.16f, 0.0f); break;
	case 2: glTranslatef(0.0f, -0.32f, 0.0f); break;
	case 3: glTranslatef(0.16f, -0.16f, 0.0f); break;
	default: break;
	}
	if (Items::map != nullptr && shown.item.itemID == Items::map->getShiftedIndex())
	{
		bindTexture(u"/misc/mapbg.png");
		Tesselator &t = Tesselator::instance;
		glRotatef(180.0f, 0.0f, 1.0f, 0.0f);
		glRotatef(180.0f, 0.0f, 0.0f, 1.0f);
		glScalef(0.00390625f, 0.00390625f, 0.00390625f);
		glTranslatef(-65.0f, -107.0f, -3.0f);
		glNormal3f(0.0f, 0.0f, -1.0f);
		t.begin();
		const int_t border = 7;
		t.vertexUV(0 - border, 128 + border, 0.0, 0.0, 1.0);
		t.vertexUV(128 + border, 128 + border, 0.0, 1.0, 1.0);
		t.vertexUV(128 + border, 0 - border, 0.0, 1.0, 0.0);
		t.vertexUV(0 - border, 0 - border, 0.0, 0.0, 0.0);
		t.end();
		MapData *data = ItemMap::getMapData(static_cast<short_t>(shown.item.itemDamage), frame.level);
		if (data != nullptr)
		{
			static std::unique_ptr<MapItemRenderer> mapRenderer;
			if (mapRenderer == nullptr)
				mapRenderer = std::make_unique<MapItemRenderer>(getFont(), *entityRenderDispatcher.options);
			mapRenderer->render(*data, *entityRenderDispatcher.textures);
		}
	}
	else
	{
		bool compass = Items::compass != nullptr && shown.item.itemID == Items::compass->getShiftedIndex();
		if (compass)
			entityRenderDispatcher.textures->setFrameCompass(frame.x, frame.z, Mth::wrapDegrees(static_cast<float>(180 + frame.dir * 90)));
		ItemRenderer::forceRotation = true;
		EntityRenderDispatcher::getItemRenderer().render(shown, 0.0, 0.0, 0.0, 0.0f, 0.0f);
		ItemRenderer::forceRotation = false;
		if (compass)
			entityRenderDispatcher.textures->restoreCompass();
	}
	glPopMatrix();
}
