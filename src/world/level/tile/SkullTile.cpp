#include "world/level/tile/SkullTile.h"
#include "world/item/Item.h"

#include "nbt/CompoundTag.h"
#include "util/Memory.h"
#include "world/entity/EntityIO.h"
#include "world/entity/Mob.h"
#include "world/entity/player/Player.h"
#include "world/item/ItemInstance.h"
#include "world/item/Items.h"
#include "world/level/Level.h"
#include "world/level/tile/SoulSandTile.h"
#include "world/level/tile/entity/SkullTileEntity.h"

SkullTile::SkullTile(int_t id) : Tile(id, 104, Material::circuits())
{
	Tile::isEntityTile[id] = true;
	setShape(0.25f, 0.0f, 0.25f, 0.75f, 0.5f, 0.75f);
	updateCachedProperties();
}

int_t SkullTile::getTexture(Facing face, int_t data)
{
	(void)data;
	return Tile::soulSand.getTexture(face);
}

void SkullTile::updateShape(LevelSource &level, int_t x, int_t y, int_t z)
{
	switch (level.getData(x, y, z) & 7)
	{
	case 2: setShape(0.25f, 0.25f, 0.5f, 0.75f, 0.75f, 1.0f); break;
	case 3: setShape(0.25f, 0.25f, 0.0f, 0.75f, 0.75f, 0.5f); break;
	case 4: setShape(0.5f, 0.25f, 0.25f, 1.0f, 0.75f, 0.75f); break;
	case 5: setShape(0.0f, 0.25f, 0.25f, 0.5f, 0.75f, 0.75f); break;
	default: setShape(0.25f, 0.0f, 0.25f, 0.75f, 0.5f, 0.75f); break;
	}
}

AABB *SkullTile::getAABB(Level &level, int_t x, int_t y, int_t z)
{
	updateShape(level, x, y, z);
	return Tile::getAABB(level, x, y, z);
}

void SkullTile::onPlace(Level &level, int_t x, int_t y, int_t z)
{
	level.setTileEntity(x, y, z, Util::make_shared<SkullTileEntity>());
}

void SkullTile::playerWillDestroy(Level &level, int_t x, int_t y, int_t z, int_t data, Player &player)
{
	// creative: no drop
	if (player.abilities.instabuild)
		level.setDataNoUpdate(x, y, z, data | 8);
}

void SkullTile::onRemove(Level &level, int_t x, int_t y, int_t z)
{
	if (level.isOnline)
		return;
	int_t data = level.getData(x, y, z);
	auto skull = std::dynamic_pointer_cast<SkullTileEntity>(level.getTileEntity(x, y, z));
	if ((data & 8) == 0)
	{
		ItemInstance drop(Items::skull->getShiftedIndex(), 1, skull != nullptr ? skull->getSkullType() : 0);
		if (skull != nullptr && skull->getSkullType() == 3 && !skull->getExtraType().empty())
		{
			drop.otherTag = Util::make_shared<CompoundTag>();
			drop.otherTag->putString(u"SkullOwner", skull->getExtraType());
		}
		popResource(level, x, y, z, drop);
	}
	level.removeTileEntity(x, y, z);
}

int_t SkullTile::getResource(int_t data, Random &random)
{
	(void)data;
	(void)random;
	return Items::skull->getShiftedIndex();
}

void SkullTile::spawnResourcesBonus(Level &level, int_t x, int_t y, int_t z, int_t data, float chance, int_t bonus)
{
	// the drop comes from onRemove, it knows the skull type
	(void)level; (void)x; (void)y; (void)z; (void)data; (void)chance; (void)bonus;
}

bool SkullTile::isSkull(Level &level, int_t x, int_t y, int_t z, int_t type)
{
	if (level.getTile(x, y, z) != id)
		return false;
	auto skull = std::dynamic_pointer_cast<SkullTileEntity>(level.getTileEntity(x, y, z));
	return skull != nullptr && skull->getSkullType() == type;
}

void SkullTile::checkWitherSpawn(Level &level, int_t x, int_t y, int_t z, SkullTileEntity &skull)
{
	if (skull.getSkullType() != 1 || y < 2 || level.difficulty <= 0 || level.isOnline)
		return;
	const int_t sand = Tile::soulSand.id;

	// dx/dz: the direction the row of skulls runs in
	for (int_t axis = 0; axis < 2; ++axis)
	{
		int_t dx = axis == 0 ? 0 : 1;
		int_t dz = axis == 0 ? 1 : 0;
		for (int_t i = -2; i <= 0; ++i)
		{
			int_t bx = x + dx * i;
			int_t bz = z + dz * i;
			if (level.getTile(bx, y - 1, bz) != sand
				|| level.getTile(bx + dx, y - 1, bz + dz) != sand
				|| level.getTile(bx + dx, y - 2, bz + dz) != sand
				|| level.getTile(bx + dx * 2, y - 1, bz + dz * 2) != sand
				|| !isSkull(level, bx, y, bz, 1)
				|| !isSkull(level, bx + dx, y, bz + dz, 1)
				|| !isSkull(level, bx + dx * 2, y, bz + dz * 2, 1))
				continue;

			std::shared_ptr<Entity> wither = EntityIO::newEntity(u"WitherBoss", level);
			if (wither == nullptr)
				return;

			for (int_t k = 0; k < 3; ++k)
				level.setDataNoUpdate(bx + dx * k, y, bz + dz * k, 8);
			for (int_t k = 0; k < 3; ++k)
				level.setTileAndData(bx + dx * k, y, bz + dz * k, 0, 0);
			for (int_t k = 0; k < 3; ++k)
				level.setTileAndData(bx + dx * k, y - 1, bz + dz * k, 0, 0);
			level.setTileAndData(bx + dx, y - 2, bz + dz, 0, 0);

			if (axis == 0)
			{
				wither->moveTo(x + 0.5, y - 1.45, bz + 1.5, 90.0f, 0.0f);
				if (Mob *mob = dynamic_cast<Mob *>(wither.get()))
					mob->yBodyRot = 90.0f;
			}
			else
				wither->moveTo(bx + 1.5, y - 1.45, z + 0.5, 0.0f, 0.0f);
			if (Mob *mob = dynamic_cast<Mob *>(wither.get()))
				mob->onSummoned();
			level.addEntity(wither);

			for (int_t k = 0; k < 120; ++k)
				level.addParticle(u"snowballpoof", bx + dx + level.random.nextDouble(), y - 2 + level.random.nextDouble() * 3.9,
					bz + dz + level.random.nextDouble(), 0.0, 0.0, 0.0);
			return;
		}
	}
}
