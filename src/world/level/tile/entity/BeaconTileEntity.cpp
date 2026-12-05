#include "world/level/tile/entity/BeaconTileEntity.h"

#include "nbt/CompoundTag.h"
#include "world/entity/Entity.h"
#include "world/entity/effect/MobEffect.h"
#include "world/entity/player/Player.h"
#include "world/item/Items.h"
#include "world/item/Item.h"
#include "world/level/Level.h"
#include "world/level/tile/Tile.h"
#include "world/phys/AABB.h"

const int_t BeaconTileEntity::EFFECT_COUNT[4] = {2, 2, 1, 1};

MobEffect *const *BeaconTileEntity::effectsForLevel(int_t level)
{
	static MobEffect *const level0[2] = {&MobEffect::movementSpeed, &MobEffect::digSpeed};
	static MobEffect *const level1[2] = {&MobEffect::damageResistance, &MobEffect::jump};
	static MobEffect *const level2[1] = {&MobEffect::damageBoost};
	static MobEffect *const level3[1] = {&MobEffect::regeneration};
	switch (level)
	{
	case 0: return level0;
	case 1: return level1;
	case 2: return level2;
	default: return level3;
	}
}

void BeaconTileEntity::tick()
{
	if (level->time % 80L == 0L)
	{
		updateLevels();
		spreadEffects();
	}
}

void BeaconTileEntity::spreadEffects()
{
	if (!active || levels <= 0 || level->isOnline || primaryEffect <= 0)
		return;
	double range = levels * 10 + 10;
	int_t amplifier = levels >= 4 && primaryEffect == secondaryEffect ? 1 : 0;
	AABB *box = AABB::newTemp(x, y, z, x + 1, y + 1, z + 1)->grow(range, range, range);
	box->y1 = Level::DEPTH;
	auto players = level->getEntitiesOfCondition([](Entity &entity) { return entity.isPlayer(); }, *box);
	for (auto &entity : players)
		if (auto *player = dynamic_cast<Player *>(entity.get()))
			player->addEffect(MobEffectInstance(primaryEffect, 180, amplifier, true));
	if (levels >= 4 && primaryEffect != secondaryEffect && secondaryEffect > 0)
		for (auto &entity : players)
			if (auto *player = dynamic_cast<Player *>(entity.get()))
				player->addEffect(MobEffectInstance(secondaryEffect, 180, 0, true));
}

void BeaconTileEntity::updateLevels()
{
	if (!level->canSeeSky(x, y + 1, z))
	{
		active = false;
		levels = 0;
		return;
	}
	active = true;
	levels = 0;
	for (int_t step = 1; step <= 4; levels = step++)
	{
		int_t yy = y - step;
		if (yy < 0)
			break;
		bool full = true;
		for (int_t xx = x - step; xx <= x + step && full; ++xx)
			for (int_t zz = z - step; zz <= z + step; ++zz)
			{
				int_t tile = level->getTile(xx, yy, zz);
				if (tile != Tile::emeraldBlock.id && tile != Tile::goldBlock.id && tile != Tile::diamondBlock.id && tile != Tile::ironBlock.id)
				{
					full = false;
					break;
				}
			}
		if (!full)
			break;
	}
	if (levels == 0)
		active = false;
}

float BeaconTileEntity::getBeamAngle()
{
	if (!active)
		return 0.0f;
	int_t passed = static_cast<int_t>(level->time - lastBeamRenderTime);
	lastBeamRenderTime = level->time;
	if (passed > 1)
	{
		beamAngle -= passed / 40.0f;
		if (beamAngle < 0.0f)
			beamAngle = 0.0f;
	}
	beamAngle += 0.025f;
	if (beamAngle > 1.0f)
		beamAngle = 1.0f;
	return beamAngle;
}

void BeaconTileEntity::setPrimaryEffect(int_t id)
{
	primaryEffect = 0;
	for (int_t i = 0; i < levels && i < 3; ++i)
		for (int_t k = 0; k < EFFECT_COUNT[i]; ++k)
			if (effectsForLevel(i)[k]->id == id)
			{
				primaryEffect = id;
				return;
			}
}

void BeaconTileEntity::setSecondaryEffect(int_t id)
{
	secondaryEffect = 0;
	if (levels < 4)
		return;
	for (int_t i = 0; i < 4; ++i)
		for (int_t k = 0; k < EFFECT_COUNT[i]; ++k)
			if (effectsForLevel(i)[k]->id == id)
			{
				secondaryEffect = id;
				return;
			}
}

void BeaconTileEntity::load(CompoundTag &tag)
{
	TileEntity::load(tag);
	primaryEffect = tag.getInt(u"Primary");
	secondaryEffect = tag.getInt(u"Secondary");
	levels = tag.getInt(u"Levels");
}

void BeaconTileEntity::save(CompoundTag &tag)
{
	TileEntity::save(tag);
	tag.putInt(u"Primary", primaryEffect);
	tag.putInt(u"Secondary", secondaryEffect);
	tag.putInt(u"Levels", levels);
}

ItemInstance BeaconTileEntity::decrStackSize(int_t slot, int_t count)
{
	if (slot != 0 || payment.isEmpty())
		return ItemInstance();
	if (count >= payment.stackSize)
	{
		ItemInstance taken = payment;
		payment = ItemInstance();
		return taken;
	}
	payment.stackSize -= count;
	return ItemInstance(payment.itemID, count, payment.itemDamage);
}

void BeaconTileEntity::setInventorySlotContents(int_t slot, const ItemInstance &item)
{
	if (slot == 0)
		payment = item;
}

bool BeaconTileEntity::isPayment(const ItemInstance &item)
{
	return item.itemID == Items::emerald->getShiftedIndex() || item.itemID == Items::diamond->getShiftedIndex()
		|| item.itemID == Items::ingotGold->getShiftedIndex() || item.itemID == Items::ingotIron->getShiftedIndex();
}

bool BeaconTileEntity::canInteractWith(Player &player) const
{
	if (level == nullptr || level->getTileEntity(x, y, z).get() != this)
		return false;
	return player.distanceToSqr(x + 0.5, y + 0.5, z + 0.5) <= 64.0;
}
