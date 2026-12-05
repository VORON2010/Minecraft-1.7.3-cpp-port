#include "world/level/tile/TreeTile.h"

#include "world/level/Level.h"
#include "world/level/tile/LeafTile.h"

TreeTile::TreeTile(int_t id) : Tile(id, Material::wood)
{
	tex = 20;
}

int_t TreeTile::getResourceCount(Random &random)
{
	return 1;
}

int_t TreeTile::getResource(int_t data, Random &random)
{
	return id;
}

void TreeTile::onRemove(Level &level, int_t x, int_t y, int_t z)
{
	if (level.isOnline || !level.hasChunksAt(x, y, z, LeafTile::REQUIRED_WOOD_RANGE + 1))
		return;

	for (int_t dx = -LeafTile::REQUIRED_WOOD_RANGE; dx <= LeafTile::REQUIRED_WOOD_RANGE; ++dx)
	{
		for (int_t dy = -LeafTile::REQUIRED_WOOD_RANGE; dy <= LeafTile::REQUIRED_WOOD_RANGE; ++dy)
		{
			for (int_t dz = -LeafTile::REQUIRED_WOOD_RANGE; dz <= LeafTile::REQUIRED_WOOD_RANGE; ++dz)
			{
				int_t leafX = x + dx;
				int_t leafY = y + dy;
				int_t leafZ = z + dz;
				if (level.getTile(leafX, leafY, leafZ) != Tile::leaves.id)
					continue;

				int_t data = level.getData(leafX, leafY, leafZ);
				level.setDataNoUpdate(leafX, leafY, leafZ, data | LeafTile::CHECK_DECAY_BIT);
			}
		}
	}
}

int_t TreeTile::getTexture(Facing face, int_t data)
{
	int_t axis = data & 12;
	int_t type = data & TRUNK_TYPE_MASK;
	if (axis == 0 && (face == Facing::UP || face == Facing::DOWN))
		return 21;
	if (axis == 4 && (face == Facing::EAST || face == Facing::WEST))
		return 21;
	if (axis == 8 && (face == Facing::NORTH || face == Facing::SOUTH))
		return 21;
	if (type == SPRUCE_TRUNK)
		return 116;
	if (type == BIRCH_TRUNK)
		return 117;
	if (type == 3)
		return 153;
	return 20;
}

int_t TreeTile::getSpawnResourcesAuxValue(int_t data)
{
	return data & 3;
}

int_t TreeTile::getPlacementData(Level &level, int_t x, int_t y, int_t z, Facing face, float clickX, float clickY, float clickZ, int_t data)
{
	(void)level; (void)x; (void)y; (void)z; (void)clickX; (void)clickY; (void)clickZ;
	int_t axis = 0;
	switch (face)
	{
	case Facing::NORTH:
	case Facing::SOUTH:
		axis = 8;
		break;
	case Facing::WEST:
	case Facing::EAST:
		axis = 4;
		break;
	default:
		break;
	}
	return (data & 3) | axis;
}
