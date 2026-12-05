#include "world/level/tile/RedstoneLampTile.h"

#include "world/level/Level.h"

RedstoneLampTile::RedstoneLampTile(int_t id, bool lit) : Tile(id, lit ? 212 : 211, Material::redstoneLamp()), lit(lit)
{
}

void RedstoneLampTile::onPlace(Level &level, int_t x, int_t y, int_t z)
{
	if (level.isOnline)
		return;
	if (lit && !level.hasNeighborSignal(x, y, z))
		level.scheduleBlockUpdate(x, y, z, id, 4);
	else if (!lit && level.hasNeighborSignal(x, y, z))
		level.setTile(x, y, z, Tile::redstoneLampLit.id);
}

void RedstoneLampTile::neighborChanged(Level &level, int_t x, int_t y, int_t z, int_t tile)
{
	(void)tile;
	onPlace(level, x, y, z);
}

void RedstoneLampTile::tick(Level &level, int_t x, int_t y, int_t z, Random &random)
{
	(void)random;
	if (!level.isOnline && lit && !level.hasNeighborSignal(x, y, z))
		level.setTile(x, y, z, Tile::redstoneLamp.id);
}

int_t RedstoneLampTile::getResource(int_t data, Random &random)
{
	(void)data;
	(void)random;
	return Tile::redstoneLamp.id;
}
