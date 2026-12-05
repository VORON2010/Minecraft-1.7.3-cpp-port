#include "world/level/tile/WallTile.h"
#include "world/level/tile/FenceGateTile.h"

#include "world/level/Level.h"
#include "world/phys/AABB.h"

WallTile::WallTile(int_t id, Tile &baseTile) : Tile(id, baseTile.tex, baseTile.material), baseTile(baseTile)
{
	updateCachedProperties();
}

int_t WallTile::getTexture(Facing face, int_t data)
{
	return data == 1 ? Tile::mossyCobblestone.tex : baseTile.getTexture(face);
}

bool WallTile::isPathfindable(LevelSource &level, int_t x, int_t y, int_t z)
{
	(void)level; (void)x; (void)y; (void)z;
	return false;
}

void WallTile::updateShape(LevelSource &level, int_t x, int_t y, int_t z)
{
	bool north = connectsTo(level, x, y, z - 1);
	bool south = connectsTo(level, x, y, z + 1);
	bool west = connectsTo(level, x - 1, y, z);
	bool east = connectsTo(level, x + 1, y, z);
	float x0 = 0.25f, x1 = 0.75f, z0 = 0.25f, z1 = 0.75f, y1 = 1.0f;
	if (north)
		z0 = 0.0f;
	if (south)
		z1 = 1.0f;
	if (west)
		x0 = 0.0f;
	if (east)
		x1 = 1.0f;
	if (north && south && !west && !east)
	{
		y1 = 0.8125f;
		x0 = 0.3125f;
		x1 = 0.6875f;
	}
	else if (!north && !south && west && east)
	{
		y1 = 0.8125f;
		z0 = 0.3125f;
		z1 = 0.6875f;
	}
	setShape(x0, 0.0f, z0, x1, y1, z1);
}

AABB *WallTile::getAABB(Level &level, int_t x, int_t y, int_t z)
{
	updateShape(level, x, y, z);
	yy1 = 1.5;
	return Tile::getAABB(level, x, y, z);
}

bool WallTile::connectsTo(LevelSource &level, int_t x, int_t y, int_t z)
{
	int_t tile = level.getTile(x, y, z);
	if (tile == id || tile == Tile::fenceGate.id)
		return true;
	Tile *other = Tile::tiles[tile];
	return other != nullptr && other->material.isSolidBlocking() && other->isCubeShaped() ? &other->material != &Material::pumpkin() : false;
}

bool WallTile::shouldRenderFace(LevelSource &level, int_t x, int_t y, int_t z, Facing face)
{
	return face == Facing::DOWN ? Tile::shouldRenderFace(level, x, y, z, face) : true;
}

jstring WallTile::getDescriptionIdForData(int_t data)
{
	return descriptionId + (data == 1 ? u".mossy" : u".normal");
}
