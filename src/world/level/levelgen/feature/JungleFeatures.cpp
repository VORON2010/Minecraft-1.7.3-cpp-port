#include "world/level/levelgen/feature/JungleFeatures.h"

#include <cstdlib>

#include "world/level/Level.h"
#include "world/level/tile/Tile.h"
#include "world/level/tile/DirtTile.h"
#include "world/level/tile/GrassTile.h"
#include "world/level/tile/LeafTile.h"
#include "world/level/tile/LiquidTile.h"
#include "world/level/tile/SandTile.h"
#include "world/level/tile/SaplingTile.h"
#include "world/level/tile/SlabTile.h"
#include "world/level/tile/TreeTile.h"
#include "world/level/tile/VineTile.h"
#include "util/Mth.h"

bool MegaTreeFeature::place(Level &level, Random &random, int_t x, int_t y, int_t z)
{
	int_t height = random.nextInt(3) + baseHeight;
	bool free = true;
	if (y < 1 || y + height + 1 > Level::DEPTH)
		return false;

	for (int_t yy = y; yy <= y + 1 + height; yy++)
	{
		int_t r = 2;
		if (yy == y)
			r = 1;
		if (yy >= y + 1 + height - 2)
			r = 2;
		for (int_t xx = x - r; xx <= x + r && free; xx++)
		{
			for (int_t zz = z - r; zz <= z + r && free; zz++)
			{
				if (yy >= 0 && yy < Level::DEPTH)
				{
					int_t t = level.getTile(xx, yy, zz);
					if (t != 0 && t != Tile::leaves.id && t != Tile::grass.id && t != Tile::dirt.id && t != Tile::treeTrunk.id && t != Tile::sapling.id)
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

	level.setTileAndDataNoUpdate(x, y - 1, z, Tile::dirt.id, 0);
	level.setTileAndDataNoUpdate(x + 1, y - 1, z, Tile::dirt.id, 0);
	level.setTileAndDataNoUpdate(x, y - 1, z + 1, Tile::dirt.id, 0);
	level.setTileAndDataNoUpdate(x + 1, y - 1, z + 1, Tile::dirt.id, 0);
	placeLeaves(level, x, z, y + height, 2, random);

	for (int_t branchY = y + height - 2 - random.nextInt(4); branchY > y + height / 2; branchY -= 2 + random.nextInt(4))
	{
		float angle = random.nextFloat() * Mth::PI * 2.0f;
		int_t bx = x + static_cast<int_t>(0.5f + Mth::cos(angle) * 4.0f);
		int_t bz = z + static_cast<int_t>(0.5f + Mth::sin(angle) * 4.0f);
		placeLeaves(level, bx, bz, branchY, 0, random);
		for (int_t b = 0; b < 5; b++)
		{
			bx = x + static_cast<int_t>(1.5f + Mth::cos(angle) * static_cast<float>(b));
			bz = z + static_cast<int_t>(1.5f + Mth::sin(angle) * static_cast<float>(b));
			setBlock(level, bx, branchY - 3 + b / 2, bz, Tile::treeTrunk.id, trunkType);
		}
	}

	for (int_t hh = 0; hh < height; hh++)
	{
		int_t t = level.getTile(x, y + hh, z);
		if (t == 0 || t == Tile::leaves.id)
		{
			setBlock(level, x, y + hh, z, Tile::treeTrunk.id, trunkType);
			if (hh > 0)
			{
				if (random.nextInt(3) > 0 && level.isEmptyTile(x - 1, y + hh, z))
					setBlock(level, x - 1, y + hh, z, Tile::vine.id, 8);
				if (random.nextInt(3) > 0 && level.isEmptyTile(x, y + hh, z - 1))
					setBlock(level, x, y + hh, z - 1, Tile::vine.id, 1);
			}
		}

		if (hh < height - 1)
		{
			t = level.getTile(x + 1, y + hh, z);
			if (t == 0 || t == Tile::leaves.id)
			{
				setBlock(level, x + 1, y + hh, z, Tile::treeTrunk.id, trunkType);
				if (hh > 0)
				{
					if (random.nextInt(3) > 0 && level.isEmptyTile(x + 2, y + hh, z))
						setBlock(level, x + 2, y + hh, z, Tile::vine.id, 2);
					if (random.nextInt(3) > 0 && level.isEmptyTile(x + 1, y + hh, z - 1))
						setBlock(level, x + 1, y + hh, z - 1, Tile::vine.id, 1);
				}
			}

			t = level.getTile(x + 1, y + hh, z + 1);
			if (t == 0 || t == Tile::leaves.id)
			{
				setBlock(level, x + 1, y + hh, z + 1, Tile::treeTrunk.id, trunkType);
				if (hh > 0)
				{
					if (random.nextInt(3) > 0 && level.isEmptyTile(x + 2, y + hh, z + 1))
						setBlock(level, x + 2, y + hh, z + 1, Tile::vine.id, 2);
					if (random.nextInt(3) > 0 && level.isEmptyTile(x + 1, y + hh, z + 2))
						setBlock(level, x + 1, y + hh, z + 2, Tile::vine.id, 4);
				}
			}

			t = level.getTile(x, y + hh, z + 1);
			if (t == 0 || t == Tile::leaves.id)
			{
				setBlock(level, x, y + hh, z + 1, Tile::treeTrunk.id, trunkType);
				if (hh > 0)
				{
					if (random.nextInt(3) > 0 && level.isEmptyTile(x - 1, y + hh, z + 1))
						setBlock(level, x - 1, y + hh, z + 1, Tile::vine.id, 8);
					if (random.nextInt(3) > 0 && level.isEmptyTile(x, y + hh, z + 2))
						setBlock(level, x, y + hh, z + 2, Tile::vine.id, 4);
				}
			}
		}
	}

	return true;
}

void MegaTreeFeature::placeLeaves(Level &level, int_t x, int_t z, int_t y, int_t radius, Random &random)
{
	const int_t layers = 2;
	for (int_t yy = y - layers; yy <= y; yy++)
	{
		int_t yo = yy - y;
		int_t offs = radius + 1 - yo;
		for (int_t xx = x - offs; xx <= x + offs + 1; xx++)
		{
			int_t xo = xx - x;
			for (int_t zz = z - offs; zz <= z + offs + 1; zz++)
			{
				int_t zo = zz - z;
				if ((xo >= 0 || zo >= 0 || xo * xo + zo * zo <= offs * offs)
					&& ((xo <= 0 && zo <= 0) || xo * xo + zo * zo <= (offs + 1) * (offs + 1))
					&& (random.nextInt(4) != 0 || xo * xo + zo * zo <= (offs - 1) * (offs - 1)))
				{
					int_t t = level.getTile(xx, yy, zz);
					if (t == 0 || t == Tile::leaves.id)
						setBlock(level, xx, yy, zz, Tile::leaves.id, leafType);
				}
			}
		}
	}
}

bool GroundBushFeature::place(Level &level, Random &random, int_t x, int_t y, int_t z)
{
	int_t t = 0;
	while (((t = level.getTile(x, y, z)) == 0 || t == Tile::leaves.id) && y > 0)
		y--;

	t = level.getTile(x, y, z);
	if (t == Tile::dirt.id || t == Tile::grass.id)
	{
		setBlock(level, x, ++y, z, Tile::treeTrunk.id, trunkType);
		for (int_t yy = y; yy <= y + 2; yy++)
		{
			int_t yo = yy - y;
			int_t offs = 2 - yo;
			for (int_t xx = x - offs; xx <= x + offs; xx++)
			{
				int_t xo = xx - x;
				for (int_t zz = z - offs; zz <= z + offs; zz++)
				{
					int_t zo = zz - z;
					if ((std::abs(xo) != offs || std::abs(zo) != offs || random.nextInt(2) != 0) && !Tile::solid[level.getTile(xx, yy, zz)])
						setBlock(level, xx, yy, zz, Tile::leaves.id, leafType);
				}
			}
		}
	}
	return true;
}

bool VinesFeature::place(Level &level, Random &random, int_t x, int_t y, int_t z)
{
	// Directions.OPPOSITE и Facings.FROM_DIR из 1.5.2
	static const int_t OPPOSITE[6] = { 1, 0, 3, 2, 5, 4 };
	static const int_t FROM_DIR[6] = { -1, -1, 2, 0, 1, 3 };
	int_t ox = x;
	int_t oz = z;
	while (y < Level::DEPTH)
	{
		if (level.isEmptyTile(x, y, z))
		{
			for (int_t face = 2; face <= 5; face++)
			{
				if (Tile::vine.mayPlaceOnFace(level, x, y, z, static_cast<Facing>(face)))
				{
					level.setTileAndDataNoUpdate(x, y, z, Tile::vine.id, 1 << FROM_DIR[OPPOSITE[face]]);
					break;
				}
			}
		}
		else
		{
			x = ox + random.nextInt(4) - random.nextInt(4);
			z = oz + random.nextInt(4) - random.nextInt(4);
		}
		y++;
	}
	return true;
}

bool DesertWellFeature::place(Level &level, Random &random, int_t x, int_t y, int_t z)
{
	(void)random;
	while (level.isEmptyTile(x, y, z) && y > 2)
		y--;

	if (level.getTile(x, y, z) != Tile::sand.id)
		return false;

	for (int_t xx = -2; xx <= 2; xx++)
		for (int_t zz = -2; zz <= 2; zz++)
			if (level.isEmptyTile(x + xx, y - 1, z + zz) && level.isEmptyTile(x + xx, y - 2, z + zz))
				return false;

	for (int_t yy = -1; yy <= 0; yy++)
		for (int_t xx = -2; xx <= 2; xx++)
			for (int_t zz = -2; zz <= 2; zz++)
				level.setTileAndDataNoUpdate(x + xx, y + yy, z + zz, Tile::sandstone.id, 0);

	level.setTileAndDataNoUpdate(x, y, z, Tile::water.id, 0);
	level.setTileAndDataNoUpdate(x - 1, y, z, Tile::water.id, 0);
	level.setTileAndDataNoUpdate(x + 1, y, z, Tile::water.id, 0);
	level.setTileAndDataNoUpdate(x, y, z - 1, Tile::water.id, 0);
	level.setTileAndDataNoUpdate(x, y, z + 1, Tile::water.id, 0);

	for (int_t xx = -2; xx <= 2; xx++)
		for (int_t zz = -2; zz <= 2; zz++)
			if (xx == -2 || xx == 2 || zz == -2 || zz == 2)
				level.setTileAndDataNoUpdate(x + xx, y + 1, z + zz, Tile::sandstone.id, 0);

	level.setTileAndDataNoUpdate(x + 2, y + 1, z, Tile::slabSingle.id, 1);
	level.setTileAndDataNoUpdate(x - 2, y + 1, z, Tile::slabSingle.id, 1);
	level.setTileAndDataNoUpdate(x, y + 1, z + 2, Tile::slabSingle.id, 1);
	level.setTileAndDataNoUpdate(x, y + 1, z - 2, Tile::slabSingle.id, 1);

	for (int_t xx = -1; xx <= 1; xx++)
		for (int_t zz = -1; zz <= 1; zz++)
			if (xx == 0 && zz == 0)
				level.setTileAndDataNoUpdate(x + xx, y + 4, z + zz, Tile::sandstone.id, 0);
			else
				level.setTileAndDataNoUpdate(x + xx, y + 4, z + zz, Tile::slabSingle.id, 1);

	for (int_t yy = 1; yy <= 3; yy++)
	{
		level.setTileAndDataNoUpdate(x - 1, y + yy, z - 1, Tile::sandstone.id, 0);
		level.setTileAndDataNoUpdate(x - 1, y + yy, z + 1, Tile::sandstone.id, 0);
		level.setTileAndDataNoUpdate(x + 1, y + yy, z - 1, Tile::sandstone.id, 0);
		level.setTileAndDataNoUpdate(x + 1, y + yy, z + 1, Tile::sandstone.id, 0);
	}
	return true;
}
