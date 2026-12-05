#include "world/level/levelgen/feature/TreeFeature.h"

#include <cstdlib>

#include "world/level/Level.h"

#include "world/level/tile/Tile.h"
#include "world/level/tile/GrassTile.h"
#include "world/level/tile/DirtTile.h"
#include "world/level/tile/TreeTile.h"
#include "world/level/tile/LeafTile.h"
#include "world/level/tile/VineTile.h"

void Feature::setBlock(Level &level, int_t x, int_t y, int_t z, int_t tile, int_t data)
{
	if (doUpdate)
		level.setTileAndData(x, y, z, tile, data);
	else
		level.setTileAndDataNoUpdate(x, y, z, tile, data);
}

namespace
{
	const int_t DIR_X[4] = { 0, -1, 0, 1 };
	const int_t DIR_Z[4] = { 1, 0, -1, 0 };
	const int_t DIR_OPPOSITE[4] = { 2, 3, 0, 1 };
	const int_t COCOA_ID = 127;
}

bool TreeFeature::place(Level &level, Random &random, int_t x, int_t y, int_t z)
{
	int_t height = random.nextInt(3) + baseHeight;
	bool free = true;
	if (y < 1 || y + height + 1 > Level::DEPTH)
		return false;

	for (int_t yy = y; yy <= y + 1 + height; yy++)
	{
		int_t r = 1;
		if (yy == y)
			r = 0;
		if (yy >= y + 1 + height - 2)
			r = 2;

		for (int_t xx = x - r; xx <= x + r && free; xx++)
		{
			for (int_t zz = z - r; zz <= z + r && free; zz++)
			{
				if (yy >= 0 && yy < Level::DEPTH)
				{
					int_t t = level.getTile(xx, yy, zz);
					if (t != 0 && t != Tile::leaves.id && t != Tile::grass.id && t != Tile::dirt.id && t != Tile::treeTrunk.id)
						free = false;
				}
				else
				{
					free = false;
				}
			}
		}
	}

	if (!free)
		return false;

	int_t below = level.getTile(x, y - 1, z);
	if ((below != Tile::grass.id && below != Tile::dirt.id) || y >= Level::DEPTH - height - 1)
		return false;

	setBlock(level, x, y - 1, z, Tile::dirt.id);

	const int_t grassHeight = 3;
	const int_t extraWidth = 0;
	for (int_t yy = y - grassHeight + height; yy <= y + height; yy++)
	{
		int_t yo = yy - (y + height);
		int_t offs = extraWidth + 1 - yo / 2;
		for (int_t xx = x - offs; xx <= x + offs; xx++)
		{
			int_t xo = xx - x;
			for (int_t zz = z - offs; zz <= z + offs; zz++)
			{
				int_t zo = zz - z;
				if (std::abs(xo) != offs || std::abs(zo) != offs || (random.nextInt(2) != 0 && yo != 0))
				{
					int_t t = level.getTile(xx, yy, zz);
					if (t == 0 || t == Tile::leaves.id)
						setBlock(level, xx, yy, zz, Tile::leaves.id, leafType);
				}
			}
		}
	}

	for (int_t hh = 0; hh < height; hh++)
	{
		int_t t = level.getTile(x, y + hh, z);
		if (t == 0 || t == Tile::leaves.id)
		{
			setBlock(level, x, y + hh, z, Tile::treeTrunk.id, trunkType);
			if (addJungleFeatures && hh > 0)
			{
				if (random.nextInt(3) > 0 && level.isEmptyTile(x - 1, y + hh, z))
					setBlock(level, x - 1, y + hh, z, Tile::vine.id, 8);
				if (random.nextInt(3) > 0 && level.isEmptyTile(x + 1, y + hh, z))
					setBlock(level, x + 1, y + hh, z, Tile::vine.id, 2);
				if (random.nextInt(3) > 0 && level.isEmptyTile(x, y + hh, z - 1))
					setBlock(level, x, y + hh, z - 1, Tile::vine.id, 1);
				if (random.nextInt(3) > 0 && level.isEmptyTile(x, y + hh, z + 1))
					setBlock(level, x, y + hh, z + 1, Tile::vine.id, 4);
			}
		}
	}

	if (addJungleFeatures)
	{
		for (int_t yy = y - 3 + height; yy <= y + height; yy++)
		{
			int_t yo = yy - (y + height);
			int_t offs = 2 - yo / 2;
			for (int_t xx = x - offs; xx <= x + offs; xx++)
			{
				for (int_t zz = z - offs; zz <= z + offs; zz++)
				{
					if (level.getTile(xx, yy, zz) != Tile::leaves.id)
						continue;
					if (random.nextInt(4) == 0 && level.getTile(xx - 1, yy, zz) == 0)
						addVine(level, xx - 1, yy, zz, 8);
					if (random.nextInt(4) == 0 && level.getTile(xx + 1, yy, zz) == 0)
						addVine(level, xx + 1, yy, zz, 2);
					if (random.nextInt(4) == 0 && level.getTile(xx, yy, zz - 1) == 0)
						addVine(level, xx, yy, zz - 1, 1);
					if (random.nextInt(4) == 0 && level.getTile(xx, yy, zz + 1) == 0)
						addVine(level, xx, yy, zz + 1, 4);
				}
			}
		}

		if (random.nextInt(5) == 0 && height > 5)
		{
			for (int_t row = 0; row < 2; row++)
			{
				for (int_t dir = 0; dir < 4; dir++)
				{
					if (random.nextInt(4 - row) == 0)
					{
						int_t age = random.nextInt(3);
						// какао ставим, только если такой блок уже есть
						if (Tile::tiles[COCOA_ID] != nullptr)
							setBlock(level, x + DIR_X[DIR_OPPOSITE[dir]], y + height - 5 + row, z + DIR_Z[DIR_OPPOSITE[dir]], COCOA_ID, age << 2 | dir);
					}
				}
			}
		}
	}

	return true;
}

void TreeFeature::addVine(Level &level, int_t x, int_t y, int_t z, int_t data)
{
	setBlock(level, x, y, z, Tile::vine.id, data);
	int_t maxDir = 4;
	while (level.getTile(x, --y, z) == 0 && maxDir > 0)
	{
		setBlock(level, x, y, z, Tile::vine.id, data);
		maxDir--;
	}
}
