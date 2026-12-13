#include "client/renderer/entity/WitchRenderer.h"

#include "client/model/WitchModel.h"
#include "client/renderer/ItemInHandRenderer.h"
#include "client/renderer/Textures.h"
#include "client/renderer/TileRenderer.h"
#include "client/renderer/entity/EntityRenderDispatcher.h"
#include "pc/OpenGL.h"
#include "world/entity/Mob.h"
#include "world/item/Item.h"
#include "world/item/ItemInstance.h"
#include "world/item/Items.h"
#include "world/level/tile/Tile.h"

WitchRenderer::WitchRenderer(EntityRenderDispatcher &dispatcher)
	: MobRenderer(dispatcher, std::make_shared<WitchModel>(0.0f), 0.5f)
{
	witchModel = std::static_pointer_cast<WitchModel>(model);
}

void WitchRenderer::prepareModel(Mob &mob, float time, float speed, float a)
{
	MobRenderer::prepareModel(mob, time, speed, a);
	witchModel->itemInHand = mob.getCarriedItem() != nullptr;
	witchModel->entityId = mob.entityId;
	witchModel->tickCount = mob.tickCount;
}

void WitchRenderer::scale(Mob &mob, float a)
{
	(void)mob;
	(void)a;
	float s = 0.9375f;
	glScalef(s, s, s);
}

void WitchRenderer::additionalRendering(Mob &mob, float a)
{
	(void)a;
	glColor3f(1.0f, 1.0f, 1.0f);
	MobRenderer::additionalRendering(mob, a);
	ItemInstance *item = mob.getCarriedItem();
	if (item == nullptr || item->isEmpty() || entityRenderDispatcher.textures == nullptr)
		return;
	float br = mob.getBrightness(1.0f);
	TileRenderer tileRenderer(false, false);
	glPushMatrix();
	if (witchModel->young)
	{
		float s = 0.5f;
		glTranslatef(0.0f, 0.625f, 0.0f);
		glRotatef(-20.0f, -1.0f, 0.0f, 0.0f);
		glScalef(s, s, s);
	}
	witchModel->nose.transform(1.0f / 16.0f);
	glTranslatef(-0.0625f, 0.53125f, 0.21875f);
	Tile *tile = item->itemID >= 0 && item->itemID < static_cast<int_t>(Tile::tiles.size()) ? Tile::tiles[item->itemID] : nullptr;
	if (tile != nullptr && TileRenderer::canRender(tile->getRenderShape()))
	{
		float s = 0.5f * 0.75f;
		glTranslatef(0.0f, 0.1875f, -0.3125f);
		glRotatef(20.0f, 1.0f, 0.0f, 0.0f);
		glRotatef(45.0f, 0.0f, 1.0f, 0.0f);
		glScalef(s, -s, s);
	}
	else if (Items::bow != nullptr && item->itemID == Items::bow->getShiftedIndex())
	{
		float s = 0.625f;
		glTranslatef(0.0f, 0.125f, 0.3125f);
		glRotatef(-20.0f, 0.0f, 1.0f, 0.0f);
		glScalef(s, -s, s);
		glRotatef(-100.0f, 1.0f, 0.0f, 0.0f);
		glRotatef(45.0f, 0.0f, 1.0f, 0.0f);
	}
	else if (item->getItem() != nullptr && item->getItem()->isFull3D())
	{
		float s = 0.625f;
		if (item->getItem()->shouldRotateAroundWhenRendering())
		{
			glRotatef(180.0f, 0.0f, 0.0f, 1.0f);
			glTranslatef(0.0f, -0.125f, 0.0f);
		}
		glTranslatef(0.0f, 0.1875f, 0.0f);
		glScalef(s, -s, s);
		glRotatef(-100.0f, 1.0f, 0.0f, 0.0f);
		glRotatef(45.0f, 0.0f, 1.0f, 0.0f);
	}
	else
	{
		float s = 0.375f;
		glTranslatef(0.25f, 0.1875f, -0.1875f);
		glScalef(s, s, s);
		glRotatef(60.0f, 0.0f, 0.0f, 1.0f);
		glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
		glRotatef(20.0f, 0.0f, 0.0f, 1.0f);
	}
	glRotatef(-15.0f, 1.0f, 0.0f, 0.0f);
	glRotatef(40.0f, 0.0f, 0.0f, 1.0f);
	HeldItemRenderer::render(*entityRenderDispatcher.textures, tileRenderer, *item, br);
	glPopMatrix();
}
