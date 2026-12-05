#include "client/renderer/entity/ItemRenderer.h"

#include "client/renderer/entity/EntityRenderDispatcher.h"
#include "client/renderer/ItemInHandRenderer.h"
#include "client/Options.h"
#include "client/gui/Font.h"
#include "client/renderer/Tesselator.h"
#include "client/renderer/Textures.h"
#include "world/entity/item/EntityItem.h"
#include "world/item/ItemInstance.h"
#include "world/item/Item.h"
#include "world/item/Items.h"
#include "java/System.h"
#include "world/level/tile/Tile.h"
#include "world/level/tile/PistonBaseTile.h"

#include "java/String.h"
#include "util/Mth.h"

#include "OpenGL.h"

#ifndef GL_RESCALE_NORMAL
#define GL_RESCALE_NORMAL 32826
#endif

ItemRenderer::ItemRenderer(EntityRenderDispatcher &entityRenderDispatcher) : EntityRenderer(entityRenderDispatcher), tileRenderer(false, false)
{
	shadowRadius = 0.15f;
	shadowStrength = 0.75f;
}

bool ItemRenderer::forceRotation = false;

void ItemRenderer::render(Entity &entity, double x, double y, double z, float rot, float a)
{
	(void)rot;
	EntityItem &itemEntity = static_cast<EntityItem &>(entity);
	ItemInstance &item = itemEntity.item;
	Item *itemType = item.getItem();
	Tile *tile = item.itemID >= 0 && item.itemID < static_cast<int_t>(Tile::tiles.size()) ? Tile::tiles[item.itemID] : nullptr;
	if (itemType == nullptr && tile == nullptr)
		return;

	// the dispatcher has already set the light level as the current colour
	float light[4] = {1.0f, 1.0f, 1.0f, 1.0f};
	glGetFloatv(GL_CURRENT_COLOR, light);
	const float br = light[0];

	random.setSeed(187);
	glPushMatrix();
	float bob = Mth::sin((itemEntity.age + a) / 10.0f + itemEntity.bobOffs) * 0.1f + 0.1f;
	float spin = ((itemEntity.age + a) / 20.0f + itemEntity.bobOffs) * (180.0f / Mth::PI);
	int_t count = 1;
	if (item.stackSize > 1) count = 2;
	if (item.stackSize > 5) count = 3;
	if (item.stackSize > 20) count = 4;
	if (item.stackSize > 40) count = 5;

	glTranslatef((float)x, (float)(y + bob), (float)z);
	glEnable(GL_RESCALE_NORMAL);

	if (tile != nullptr && TileRenderer::canRender(tile->getRenderShape()))
	{
		glRotatef(spin, 0.0f, 1.0f, 0.0f);
		if (forceRotation)
		{
			glScalef(1.25f, 1.25f, 1.25f);
			glTranslatef(0.0f, 0.05f, 0.0f);
			glRotatef(-90.0f, 0.0f, 1.0f, 0.0f);
		}
		bindTexture(u"/terrain.png");
		int_t tileColor = tile->getItemColor(item.getAuxValue());
		glEnable(GL_COLOR_MATERIAL);
		glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
		glColor4f(((tileColor >> 16) & 255) / 255.0f * br, ((tileColor >> 8) & 255) / 255.0f * br, (tileColor & 255) / 255.0f * br, 1.0f);
		float scale = 0.25f;
		int_t shape = tile->getRenderShape();
		if (shape == Tile::SHAPE_CROSS_TEXTURE || shape == Tile::SHAPE_STEM || shape == Tile::SHAPE_LEVER || shape == Tile::SHAPE_TORCH)
			scale = 0.5f;
		glScalef(scale, scale, scale);
		for (int_t i = 0; i < count; ++i)
		{
			glPushMatrix();
			if (i > 0)
				glTranslatef((random.nextFloat() * 2.0f - 1.0f) * 0.2f / scale,
					(random.nextFloat() * 2.0f - 1.0f) * 0.2f / scale,
					(random.nextFloat() * 2.0f - 1.0f) * 0.2f / scale);
			bool translucent = tile->getRenderLayer() == 1;
			if (translucent)
			{
				glEnable(GL_BLEND);
				glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			}
			tileRenderer.renderTile(*tile, item.getAuxValue());
			if (translucent)
				glDisable(GL_BLEND);
			glPopMatrix();
		}
		glDisable(GL_COLOR_MATERIAL);
	}
	else if (itemType != nullptr && itemType->hasMultipleLayers())
	{
		if (forceRotation)
		{
			glScalef(0.5128205f, 0.5128205f, 0.5128205f);
			glTranslatef(0.0f, -0.05f, 0.0f);
		}
		else
			glScalef(0.5f, 0.5f, 0.5f);
		bindTexture(u"/gui/items.png");
		for (int_t layer = 0; layer <= 1; ++layer)
		{
			random.setSeed(187);
			int_t col = renderWithColor ? itemType->getLayerColor(item, layer) : 0xFFFFFF;
			float r = ((col >> 16) & 255) / 255.0f, g = ((col >> 8) & 255) / 255.0f, b = (col & 255) / 255.0f;
			renderSprite(itemEntity, itemType->getLayerIcon(item, layer), count, a, r * br, g * br, b * br);
		}
	}
	else
	{
		if (forceRotation)
		{
			glScalef(0.5128205f, 0.5128205f, 0.5128205f);
			glTranslatef(0.0f, -0.05f, 0.0f);
		}
		else
			glScalef(0.5f, 0.5f, 0.5f);
		int_t col = renderWithColor && itemType != nullptr ? itemType->getLayerColor(item, 0) : 0xFFFFFF;
		float r = ((col >> 16) & 255) / 255.0f, g = ((col >> 8) & 255) / 255.0f, b = (col & 255) / 255.0f;
		renderSprite(itemEntity, item.getIcon(), count, a, r * br, g * br, b * br);
	}

	glColor4f(br, br, br, 1.0f);
	glDisable(GL_RESCALE_NORMAL);
	glPopMatrix();
}

void ItemRenderer::renderSprite(EntityItem &itemEntity, int_t icon, int_t count, float a, float r, float g, float b)
{
	ItemInstance &item = itemEntity.item;
	Tesselator &t = Tesselator::instance;
	float uMin = (icon % 16 * 16 + 0) / 256.0f;
	float uMax = (icon % 16 * 16 + 16) / 256.0f;
	float vMin = (icon / 16 * 16 + 0) / 256.0f;
	float vMax = (icon / 16 * 16 + 16) / 256.0f;
	const float w = 1.0f, xo = 0.5f, yo = 0.25f;
	const jstring atlas = item.itemID < 256 ? u"/terrain.png" : u"/gui/items.png";

	if (entityRenderDispatcher.options != nullptr && entityRenderDispatcher.options->fancyGraphics)
	{
		glPushMatrix();
		if (forceRotation)
			glRotatef(180.0f, 0.0f, 1.0f, 0.0f);
		else
			glRotatef(((itemEntity.age + a) / 20.0f + itemEntity.bobOffs) * (180.0f / Mth::PI), 0.0f, 1.0f, 0.0f);
		const float depth = 0.0625f;
		const float gap = 0.021875f;
		int_t size = item.stackSize;
		int_t layers = size < 2 ? 1 : (size < 16 ? 2 : (size < 32 ? 3 : 4));
		glTranslatef(-xo, -yo, -((depth + gap) * layers / 2.0f));
		for (int_t i = 0; i < layers; ++i)
		{
			glTranslatef(0.0f, 0.0f, depth + gap);
			bindTexture(atlas);
			glColor4f(r, g, b, 1.0f);
			HeldItemRenderer::drawExtruded(uMax, uMin, vMin, vMax, depth);
			if (item.isFoil())
			{
				glDepthFunc(GL_EQUAL);
				glDisable(GL_LIGHTING);
				bindTexture(u"%blur%/misc/glint.png");
				glEnable(GL_BLEND);
				glBlendFunc(GL_SRC_COLOR, GL_ONE);
				float c = 0.76f;
				glColor4f(0.5f * c, 0.25f * c, 0.8f * c, 1.0f);
				glMatrixMode(GL_TEXTURE);
				const float gs = 0.125f;
				glPushMatrix();
				glScalef(gs, gs, gs);
				float shift = static_cast<float>(System::currentTimeMillis() % 3000) / 3000.0f * 8.0f;
				glTranslatef(shift, 0.0f, 0.0f);
				glRotatef(-50.0f, 0.0f, 0.0f, 1.0f);
				HeldItemRenderer::drawExtruded(0.0f, 1.0f, 0.0f, 1.0f, depth);
				glPopMatrix();
				glPushMatrix();
				glScalef(gs, gs, gs);
				shift = static_cast<float>(System::currentTimeMillis() % 4873) / 4873.0f * 8.0f;
				glTranslatef(-shift, 0.0f, 0.0f);
				glRotatef(10.0f, 0.0f, 0.0f, 1.0f);
				HeldItemRenderer::drawExtruded(0.0f, 1.0f, 0.0f, 1.0f, depth);
				glPopMatrix();
				glMatrixMode(GL_MODELVIEW);
				glDisable(GL_BLEND);
				glEnable(GL_LIGHTING);
				glDepthFunc(GL_LEQUAL);
			}
		}
		glPopMatrix();
		return;
	}

	bindTexture(atlas);
	for (int_t i = 0; i < count; ++i)
	{
		glPushMatrix();
		if (i > 0)
			glTranslatef((random.nextFloat() * 2.0f - 1.0f) * 0.3f,
				(random.nextFloat() * 2.0f - 1.0f) * 0.3f,
				(random.nextFloat() * 2.0f - 1.0f) * 0.3f);
		if (!forceRotation)
			glRotatef(180.0f - entityRenderDispatcher.playerRotY, 0.0f, 1.0f, 0.0f);
		glColor4f(r, g, b, 1.0f);
		t.begin();
		t.normal(0.0f, 1.0f, 0.0f);
		t.vertexUV(0.0f - xo, 0.0f - yo, 0.0, uMin, vMax);
		t.vertexUV(w - xo, 0.0f - yo, 0.0, uMax, vMax);
		t.vertexUV(w - xo, 1.0f - yo, 0.0, uMax, vMin);
		t.vertexUV(0.0f - xo, 1.0f - yo, 0.0, uMin, vMin);
		t.end();
		glPopMatrix();
	}
}

void ItemRenderer::renderGuiItem(Font &font, Textures &textures, ItemInstance &item, int_t x, int_t y)
{
	if (item.isEmpty())
		return;

	Tile *tile = item.itemID >= 0 && item.itemID < static_cast<int_t>(Tile::tiles.size()) ? Tile::tiles[item.itemID] : nullptr;
	
	Item *itemType = item.getItem();
	int_t color = tile != nullptr ? tile->getItemColor(item.getAuxValue()) : (itemType != nullptr ? itemType->getColor(item.getAuxValue()) : 0xFFFFFF);
	float r = static_cast<float>((color >> 16) & 0xFF) / 255.0f;
	float g = static_cast<float>((color >> 8) & 0xFF) / 255.0f;
	float b = static_cast<float>(color & 0xFF) / 255.0f;

	if (tile != nullptr && TileRenderer::canRender(tile->getRenderShape()))
	{
		textures.bind(textures.loadTexture(u"/terrain.png"));
		glPushMatrix();
		glTranslatef(static_cast<float>(x - 2), static_cast<float>(y + 3), -3.0f);
		glScalef(10.0f, 10.0f, 10.0f);
		glTranslatef(1.0f, 0.5f, 1.0f);
		glScalef(1.0f, 1.0f, -1.0f);
		glRotatef(210.0f, 1.0f, 0.0f, 0.0f);
		glRotatef(45.0f, 0.0f, 1.0f, 0.0f);
		if (renderWithColor)
			glColor4f(r, g, b, 1.0f);
		glRotatef(-90.0f, 0.0f, 1.0f, 0.0f);
		bool translucentGui = tile->getRenderLayer() == 1;
		if (translucentGui)
		{
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		}
		tileRenderer.renderGuiTile(*tile, item.getAuxValue());
		if (translucentGui)
			glDisable(GL_BLEND);
		glPopMatrix();
	}
	else if (itemType != nullptr && itemType->hasMultipleLayers())
	{
		// 1.4.7 renderGuiItem for layered items (potions, spawn eggs)
		glDisable(GL_LIGHTING);
		textures.bind(textures.loadTexture(u"/gui/items.png"));
		for (int_t layer = 0; layer <= 1; ++layer)
		{
			int_t icon = itemType->getLayerIcon(item, layer);
			int_t col = itemType->getLayerColor(item, layer);
			if (renderWithColor)
				glColor4f(((col >> 16) & 255) / 255.0f, ((col >> 8) & 255) / 255.0f, (col & 255) / 255.0f, 1.0f);
			blit(x, y, icon % 16 * 16, icon / 16 * 16, 16, 16);
		}
		glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
		glEnable(GL_LIGHTING);
	}
	else if (item.getIcon() >= 0)
	{
		glDisable(GL_LIGHTING);
		if (item.itemID < 256)
			textures.bind(textures.loadTexture(u"/terrain.png"));
		else
			textures.bind(textures.loadTexture(u"/gui/items.png"));
		if (renderWithColor)
			glColor4f(r, g, b, 1.0f);
		blit(x, y, item.getIcon() % 16 * 16, item.getIcon() / 16 * 16, 16, 16);
		glEnable(GL_LIGHTING);
	}

	if (item.isFoil())
		renderGuiFoil(textures, x, y);
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	glEnable(GL_CULL_FACE);
}

// 1.0 renderEnchantmentGlint: two scrolling layers of glint.png over the item pixels
void ItemRenderer::renderGuiFoil(Textures &textures, int_t x, int_t y)
{
	glDepthFunc(GL_EQUAL);
	glDisable(GL_LIGHTING);
	glDepthMask(false);
	textures.bind(textures.loadTexture(u"%blur%/misc/glint.png"));
	glEnable(GL_BLEND);
	glColor4f(0.5f, 0.25f, 0.8f, 1.0f);
	Tesselator &t = Tesselator::instance;
	for (int_t layer = 0; layer < 2; ++layer)
	{
		glBlendFunc(GL_SRC_COLOR, GL_ONE);
		float us = 0.00390625f;
		float vs = 0.00390625f;
		float period = 3000.0f + layer * 1873.0f;
		float u = static_cast<float>(System::currentTimeMillis() % static_cast<long_t>(period)) / period * 256.0f;
		float v = 0.0f;
		float slope = layer == 1 ? -1.0f : 4.0f;
		int_t w = 16, h = 16;
		t.begin();
		t.vertexUV(x, y + h, 0.0, (u + h * slope) * us, (v + h) * vs);
		t.vertexUV(x + w, y + h, 0.0, (u + w + h * slope) * us, (v + h) * vs);
		t.vertexUV(x + w, y, 0.0, (u + w) * us, v * vs);
		t.vertexUV(x, y, 0.0, u * us, v * vs);
		t.end();
	}
	glDisable(GL_BLEND);
	glDepthMask(true);
	glEnable(GL_LIGHTING);
	glDepthFunc(GL_LEQUAL);
}

void ItemRenderer::renderGuiItemDecorations(Font &font, Textures &textures, ItemInstance &item, int_t x, int_t y)
{
	if (item.isEmpty())
		return;
	if (item.stackSize > 1)
	{
		jstring amount = String::toString(item.stackSize);
		glDisable(GL_LIGHTING);
		glDisable(GL_DEPTH_TEST);
		font.drawShadow(amount, x + 17 - font.width(amount), y + 9, 0xFFFFFF);
		glEnable(GL_LIGHTING);
		glEnable(GL_DEPTH_TEST);
	}
	if (item.isItemDamaged())
	{
		auto fillRect = [](int_t rx, int_t ry, int_t w, int_t h, int_t color) {
			Tesselator &t = Tesselator::instance;
			t.begin();
			t.color(color);
			t.vertex(rx + 0, ry + 0, 0.0);
			t.vertex(rx + 0, ry + h, 0.0);
			t.vertex(rx + w, ry + h, 0.0);
			t.vertex(rx + w, ry + 0, 0.0);
			t.end();
		};

		int_t durabilityWidth = static_cast<int_t>(13.0 - static_cast<double>(item.itemDamage) * 13.0 / static_cast<double>(item.getMaxDamage()) + 0.5);
		int_t durabilityColor = static_cast<int_t>(255.0 - static_cast<double>(item.itemDamage) * 255.0 / static_cast<double>(item.getMaxDamage()) + 0.5);
		int_t barColor = ((255 - durabilityColor) << 16) | (durabilityColor << 8);
		int_t backgroundColor = (((255 - durabilityColor) / 4) << 16) | 16128;
		glDisable(GL_LIGHTING);
		glDisable(GL_DEPTH_TEST);
		glDisable(GL_TEXTURE_2D);
		fillRect(x + 2, y + 13, 13, 2, 0);
		fillRect(x + 2, y + 13, 12, 1, backgroundColor);
		fillRect(x + 2, y + 13, durabilityWidth, 1, barColor);
		glEnable(GL_TEXTURE_2D);
		glEnable(GL_LIGHTING);
		glEnable(GL_DEPTH_TEST);
		glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	}
}

void ItemRenderer::blit(int_t x, int_t y, int_t sx, int_t sy, int_t w, int_t h)
{
	float su = 1.0f / 256.0f;
	float sv = 1.0f / 256.0f;
	Tesselator &t = Tesselator::instance;
	t.begin();
	t.vertexUV(x + 0, y + h, 0.0, sx * su, (sy + h) * sv);
	t.vertexUV(x + w, y + h, 0.0, (sx + w) * su, (sy + h) * sv);
	t.vertexUV(x + w, y + 0, 0.0, (sx + w) * su, sy * sv);
	t.vertexUV(x + 0, y + 0, 0.0, sx * su, sy * sv);
	t.end();
}
