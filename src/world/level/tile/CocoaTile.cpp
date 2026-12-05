#include "world/level/tile/CocoaTile.h"

#include "util/Mth.h"
#include "world/entity/player/Player.h"
#include "world/item/ItemInstance.h"
#include "world/item/Items.h"
#include "world/level/Level.h"
#include "world/level/tile/TreeTile.h"
#include "world/item/Item.h"

namespace
{
	// Direction.OFFSET_X / OFFSET_Z
	const int_t OFFSET_X[4] = {0, -1, 0, 1};
	const int_t OFFSET_Z[4] = {1, 0, -1, 0};
	// Direction.FROM_FACING and Direction.OPPOSITE
	const int_t FROM_FACING[6] = {-1, -1, 2, 0, 1, 3};
	const int_t OPPOSITE[4] = {2, 3, 0, 1};
}

CocoaTile::CocoaTile(int_t id) : Tile(id, 168, Material::plants())
{
	setTicking(true);
	updateCachedProperties();
}

void CocoaTile::tick(Level &level, int_t x, int_t y, int_t z, Random &random)
{
	(void)random;
	if (!canSurvive(level, x, y, z))
	{
		spawnResources(level, x, y, z, level.getData(x, y, z));
		level.setTile(x, y, z, 0);
	}
	else if (level.random.nextInt(5) == 0)
	{
		int_t data = level.getData(x, y, z);
		int_t age = getAge(data);
		if (age < 2)
		{
			++age;
			level.setData(x, y, z, age << 2 | getFacing(data));
		}
	}
}

bool CocoaTile::canSurvive(Level &level, int_t x, int_t y, int_t z)
{
	int_t facing = getFacing(level.getData(x, y, z));
	x += OFFSET_X[facing];
	z += OFFSET_Z[facing];
	return level.getTile(x, y, z) == Tile::treeTrunk.id && (level.getData(x, y, z) & 3) == 3;
}

AABB *CocoaTile::getAABB(Level &level, int_t x, int_t y, int_t z)
{
	updateShape(level, x, y, z);
	return Tile::getAABB(level, x, y, z);
}

AABB *CocoaTile::getTileAABB(Level &level, int_t x, int_t y, int_t z)
{
	updateShape(level, x, y, z);
	return Tile::getTileAABB(level, x, y, z);
}

void CocoaTile::updateShape(LevelSource &level, int_t x, int_t y, int_t z)
{
	int_t data = level.getData(x, y, z);
	int_t facing = getFacing(data);
	int_t age = getAge(data);
	int_t width = 4 + age * 2;
	int_t height = 5 + age * 2;
	float half = width / 2.0f;
	switch (facing)
	{
	case 0:
		setShape((8.0f - half) / 16.0f, (12.0f - height) / 16.0f, (15.0f - width) / 16.0f, (8.0f + half) / 16.0f, 0.75f, 0.9375f);
		break;
	case 1:
		setShape(0.0625f, (12.0f - height) / 16.0f, (8.0f - half) / 16.0f, (1.0f + width) / 16.0f, 0.75f, (8.0f + half) / 16.0f);
		break;
	case 2:
		setShape((8.0f - half) / 16.0f, (12.0f - height) / 16.0f, 0.0625f, (8.0f + half) / 16.0f, 0.75f, (1.0f + width) / 16.0f);
		break;
	case 3:
		setShape((15.0f - width) / 16.0f, (12.0f - height) / 16.0f, (8.0f - half) / 16.0f, 0.9375f, 0.75f, (8.0f + half) / 16.0f);
		break;
	}
}

void CocoaTile::setPlacedBy(Level &level, int_t x, int_t y, int_t z, Player &player)
{
	int_t facing = ((Mth::floor(static_cast<double>(player.yRot * 4.0f / 360.0f) + 0.5) & 3) + 0) % 4;
	level.setData(x, y, z, facing);
}

int_t CocoaTile::getPlacementData(Level &level, int_t x, int_t y, int_t z, Facing face, float clickX, float clickY, float clickZ, int_t data)
{
	(void)level; (void)x; (void)y; (void)z; (void)clickX; (void)clickY; (void)clickZ; (void)data;
	int_t dir = static_cast<int_t>(face);
	if (dir == 1 || dir == 0)
		dir = 2;
	return OPPOSITE[FROM_FACING[dir]];
}

void CocoaTile::neighborChanged(Level &level, int_t x, int_t y, int_t z, int_t tile)
{
	(void)tile;
	if (!canSurvive(level, x, y, z))
	{
		spawnResources(level, x, y, z, level.getData(x, y, z));
		level.setTile(x, y, z, 0);
	}
}

void CocoaTile::spawnResourcesBonus(Level &level, int_t x, int_t y, int_t z, int_t data, float chance, int_t bonus)
{
	(void)chance;
	(void)bonus;
	if (level.isOnline)
		return;
	int_t count = getAge(data) >= 2 ? 3 : 1;
	for (int_t i = 0; i < count; ++i)
		popResource(level, x, y, z, ItemInstance(Items::dyePowder->getShiftedIndex(), 1, 3));
}
