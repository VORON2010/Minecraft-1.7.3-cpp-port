#include "client/renderer/entity/HumanoidMobRenderer.h"

#include <memory>

#include "client/model/HumanoidModel.h"
#include "client/renderer/Textures.h"
#include "client/renderer/TileRenderer.h"
#include "client/renderer/ItemInHandRenderer.h"
#include "world/entity/Mob.h"
#include "world/item/Item.h"
#include "world/item/ItemArmor.h"
#include "world/item/Items.h"
#include "client/model/SkullModel.h"
#include "world/level/tile/Tile.h"
#include "OpenGL.h"
#include "client/renderer/entity/EntityRenderDispatcher.h"

namespace
{
	const char16_t *const ARMOR_MATERIALS[] = {u"cloth", u"chain", u"iron", u"diamond", u"gold"};
}

HumanoidMobRenderer::HumanoidMobRenderer(EntityRenderDispatcher &entityRenderDispatcher, bool zombieArms, bool hasHeldItem)
	: MobRenderer(entityRenderDispatcher, std::make_shared<HumanoidModel>(), 0.5f), zombieArms(zombieArms), hasHeldItem(hasHeldItem)
{
	humanoidModel = std::static_pointer_cast<HumanoidModel>(model);
	armorParts1 = std::make_shared<HumanoidModel>(1.0f);
	armorParts2 = std::make_shared<HumanoidModel>(0.5f);
}

void HumanoidMobRenderer::translateHeldTool() const
{
	glTranslatef(0.0f, 0.1875f, 0.0f);
}

void HumanoidMobRenderer::setModel(const std::shared_ptr<Model> &model)
{
	MobRenderer::setModel(model);
	humanoidModel = std::static_pointer_cast<HumanoidModel>(model);
}

void HumanoidMobRenderer::prepareModel(Mob &mob, float time, float speed, float a)
{
	MobRenderer::prepareModel(mob, time, speed, a);
	// 1.5.2 setupAnimation: the arm is raised whenever something is in the hand
	ItemInstance *held = mob.getCarriedItem();
	bool holding = hasHeldItem || (held != nullptr && !held->isEmpty());
	humanoidModel->holdingRightHand = holding;
	humanoidModel->zombieArms = zombieArms;
	armorParts1->holdingRightHand = armorParts2->holdingRightHand = holding;
	armorParts1->zombieArms = armorParts2->zombieArms = zombieArms;
}

int_t HumanoidMobRenderer::prepareArmorFlags(Mob &mob, int_t layer, float a)
{
	(void)a;
	ItemInstance *stack = mob.getArmor(3 - layer);
	if (stack == nullptr || entityRenderDispatcher.textures == nullptr)
		return -1;
	auto *armorItem = dynamic_cast<ItemArmor *>(stack->getItem());
	if (armorItem == nullptr)
		return -1;
	entityRenderDispatcher.textures->bind(entityRenderDispatcher.textures->loadTexture(
		jstring(u"/armor/") + ARMOR_MATERIALS[armorItem->renderIndex] + u"_" + (layer == 2 ? u"2" : u"1") + u".png"));
	auto parts = layer == 2 ? armorParts2 : armorParts1;
	parts->head.visible = layer == 0;
	parts->hair.visible = layer == 0;
	parts->body.visible = layer == 1 || layer == 2;
	parts->arm0.visible = layer == 1;
	parts->arm1.visible = layer == 1;
	parts->leg0.visible = layer == 2 || layer == 3;
	parts->leg1.visible = layer == 2 || layer == 3;
	parts->attackTime = humanoidModel->attackTime;
	parts->riding = humanoidModel->riding;
	parts->young = humanoidModel->young;
	armor = parts;
	float br = mob.getBrightness(a);
	if (armorItem->renderIndex == 0)
	{
		int_t color = armorItem->getArmorColor(*stack);
		glColor3f(br * ((color >> 16) & 255) / 255.0f, br * ((color >> 8) & 255) / 255.0f, br * (color & 255) / 255.0f);
		return stack->isEnchanted() ? 31 : 16;
	}
	glColor3f(br, br, br);
	return stack->isEnchanted() ? 15 : 1;
}

void HumanoidMobRenderer::renderArmorPiece(Mob &mob, int_t layer, float a)
{
	ItemInstance *stack = mob.getArmor(3 - layer);
	auto *armorItem = stack != nullptr ? dynamic_cast<ItemArmor *>(stack->getItem()) : nullptr;
	if (armorItem == nullptr || entityRenderDispatcher.textures == nullptr)
		return;
	entityRenderDispatcher.textures->bind(entityRenderDispatcher.textures->loadTexture(
		jstring(u"/armor/") + ARMOR_MATERIALS[armorItem->renderIndex] + u"_" + (layer == 2 ? u"2" : u"1") + u"_b.png"));
	float br = mob.getBrightness(a);
	glColor3f(br, br, br);
}

void HumanoidMobRenderer::additionalRendering(Mob &mob, float a)
{
	(void)a;
	if (entityRenderDispatcher.textures == nullptr)
		return;
	float br = mob.getBrightness(1.0f);
	TileRenderer tileRenderer(false, false);

	ItemInstance *headItem = mob.getArmor(3);
	if (headItem != nullptr)
	{
		glPushMatrix();
		humanoidModel->head.translateTo(1.0f / 16.0f);
		if (headItem->itemID < 256)
		{
			Tile *tile = Tile::tiles[headItem->itemID];
			if (tile != nullptr && TileRenderer::canRender(tile->getRenderShape()))
			{
				float s = 0.625f;
				glTranslatef(0.0f, -0.25f, 0.0f);
				glRotatef(90.0f, 0.0f, 1.0f, 0.0f);
				glScalef(s, -s, -s);
			}
			HeldItemRenderer::render(*entityRenderDispatcher.textures, tileRenderer, *headItem, br);
		}
		else if (Items::skull != nullptr && headItem->itemID == Items::skull->getShiftedIndex())
		{
			float s = 1.0625f;
			glScalef(s, -s, -s);
			glColor3f(br, br, br);
			SkullRenderer::render(-0.5f, 0.0f, -0.5f, 1, 180.0f, headItem->itemDamage, jstring(), *entityRenderDispatcher.textures);
		}
		glPopMatrix();
	}

	ItemInstance *item = mob.getCarriedItem();
	if (item == nullptr || item->isEmpty())
		return;

	glPushMatrix();
	if (humanoidModel->young)
	{
		float s = 0.5f;
		glTranslatef(0.0f, 0.625f, 0.0f);
		glRotatef(-20.0f, -1.0f, 0.0f, 0.0f);
		glScalef(s, s, s);
	}
	humanoidModel->arm0.translateTo(1.0f / 16.0f);
	glTranslatef(-1.0f / 16.0f, 7.0f / 16.0f, 1.0f / 16.0f);

	Tile *tile = item->itemID >= 0 && item->itemID < static_cast<int_t>(Tile::tiles.size()) ? Tile::tiles[item->itemID] : nullptr;
	if (tile != nullptr && TileRenderer::canRender(tile->getRenderShape()))
	{
		float s = 0.5f;
		glTranslatef(0.0f, 0.1875f, -0.3125f);
		s *= 0.75f;
		glRotatef(20.0f, 1.0f, 0.0f, 0.0f);
		glRotatef(45.0f, 0.0f, 1.0f, 0.0f);
		glScalef(-s, -s, s);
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
	else if (item->getItem() && item->getItem()->isFull3D())
	{
		float s = 0.625f;
		if (item->getItem()->shouldRotateAroundWhenRendering())
		{
			glRotatef(180.0f, 0.0f, 0.0f, 1.0f);
			glTranslatef(0.0f, -0.125f, 0.0f);
		}
		translateHeldTool();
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

	HeldItemRenderer::render(*entityRenderDispatcher.textures, tileRenderer, *item, br);
	glPopMatrix();
}
