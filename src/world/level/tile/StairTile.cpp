#include "world/level/tile/StairTile.h"

#include "util/Mth.h"
#include "world/entity/player/Player.h"
#include "world/level/Level.h"
#include "world/phys/HitResult.h"
#include "world/phys/Vec3.h"

namespace
{
	// 1.5.2 StairsBlock.ROTATIONS: the two corner cells left empty for a facing (+4 when upside down)
	const int_t ROTATIONS[8][2] = {{2, 6}, {3, 7}, {2, 3}, {6, 7}, {0, 4}, {1, 5}, {0, 1}, {4, 5}};
}

StairTile::StairTile(int_t id, Tile &modelTile, int_t modelData)
	: Tile(id, modelTile.tex, modelTile.material), modelTile(modelTile), modelData(modelData)
{
	updateCachedProperties();
}

void StairTile::setPieceShape(Tile &tile, int_t data, int_t piece)
{
	data &= 3;
	if (data == 0)
	{
		if (piece == 0) tile.setShape(0.0f, 0.0f, 0.0f, 0.5f, 0.5f, 1.0f);
		else tile.setShape(0.5f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);
	}
	else if (data == 1)
	{
		if (piece == 0) tile.setShape(0.0f, 0.0f, 0.0f, 0.5f, 1.0f, 1.0f);
		else tile.setShape(0.5f, 0.0f, 0.0f, 1.0f, 0.5f, 1.0f);
	}
	else if (data == 2)
	{
		if (piece == 0) tile.setShape(0.0f, 0.0f, 0.0f, 1.0f, 0.5f, 0.5f);
		else tile.setShape(0.0f, 0.0f, 0.5f, 1.0f, 1.0f, 1.0f);
	}
	else
	{
		if (piece == 0) tile.setShape(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.5f);
		else tile.setShape(0.0f, 0.0f, 0.5f, 1.0f, 0.5f, 1.0f);
	}
}

bool StairTile::isStair(int_t tile)
{
	return tile > 0 && tile < static_cast<int_t>(Tile::tiles.size()) && dynamic_cast<StairTile *>(Tile::tiles[tile]) != nullptr;
}

bool StairTile::isSameStair(LevelSource &level, int_t x, int_t y, int_t z, int_t data)
{
	return isStair(level.getTile(x, y, z)) && level.getData(x, y, z) == data;
}

void StairTile::updateShape(LevelSource &level, int_t x, int_t y, int_t z)
{
	(void)level; (void)x; (void)y; (void)z;
	if (isCorner)
		setShape(0.5f * (cornerPart % 2), 0.5f * (cornerPart / 2 % 2), 0.5f * (cornerPart / 4 % 2),
			0.5f + 0.5f * (cornerPart % 2), 0.5f + 0.5f * (cornerPart / 2 % 2), 0.5f + 0.5f * (cornerPart / 4 % 2));
	else
		setShape(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);
}

bool StairTile::isCubeShaped()
{
	return false;
}

bool StairTile::isSolidRender()
{
	return false;
}

Tile::Shape StairTile::getRenderShape()
{
	return SHAPE_STAIRS;
}

void StairTile::setBaseShape(LevelSource &level, int_t x, int_t y, int_t z)
{
	if ((level.getData(x, y, z) & 4) != 0)
		setShape(0.0f, 0.5f, 0.0f, 1.0f, 1.0f, 1.0f);
	else
		setShape(0.0f, 0.0f, 0.0f, 1.0f, 0.5f, 1.0f);
}

bool StairTile::setInnerPieceShape(LevelSource &level, int_t x, int_t y, int_t z)
{
	int_t data = level.getData(x, y, z);
	int_t facing = data & 3;
	float y0 = 0.5f, y1 = 1.0f;
	if ((data & 4) != 0)
	{
		y0 = 0.0f;
		y1 = 0.5f;
	}
	float x0 = 0.0f, x1 = 1.0f, z0 = 0.0f, z1 = 0.5f;
	bool full = true;
	if (facing == 0)
	{
		x0 = 0.5f;
		z1 = 1.0f;
		int_t other = level.getTile(x + 1, y, z);
		int_t otherData = level.getData(x + 1, y, z);
		if (isStair(other) && (data & 4) == (otherData & 4))
		{
			int_t otherFacing = otherData & 3;
			if (otherFacing == 3 && !isSameStair(level, x, y, z + 1, data))
			{
				z1 = 0.5f;
				full = false;
			}
			else if (otherFacing == 2 && !isSameStair(level, x, y, z - 1, data))
			{
				z0 = 0.5f;
				full = false;
			}
		}
	}
	else if (facing == 1)
	{
		x1 = 0.5f;
		z1 = 1.0f;
		int_t other = level.getTile(x - 1, y, z);
		int_t otherData = level.getData(x - 1, y, z);
		if (isStair(other) && (data & 4) == (otherData & 4))
		{
			int_t otherFacing = otherData & 3;
			if (otherFacing == 3 && !isSameStair(level, x, y, z + 1, data))
			{
				z1 = 0.5f;
				full = false;
			}
			else if (otherFacing == 2 && !isSameStair(level, x, y, z - 1, data))
			{
				z0 = 0.5f;
				full = false;
			}
		}
	}
	else if (facing == 2)
	{
		z0 = 0.5f;
		z1 = 1.0f;
		int_t other = level.getTile(x, y, z + 1);
		int_t otherData = level.getData(x, y, z + 1);
		if (isStair(other) && (data & 4) == (otherData & 4))
		{
			int_t otherFacing = otherData & 3;
			if (otherFacing == 1 && !isSameStair(level, x + 1, y, z, data))
			{
				x1 = 0.5f;
				full = false;
			}
			else if (otherFacing == 0 && !isSameStair(level, x - 1, y, z, data))
			{
				x0 = 0.5f;
				full = false;
			}
		}
	}
	else if (facing == 3)
	{
		int_t other = level.getTile(x, y, z - 1);
		int_t otherData = level.getData(x, y, z - 1);
		if (isStair(other) && (data & 4) == (otherData & 4))
		{
			int_t otherFacing = otherData & 3;
			if (otherFacing == 1 && !isSameStair(level, x + 1, y, z, data))
			{
				x1 = 0.5f;
				full = false;
			}
			else if (otherFacing == 0 && !isSameStair(level, x - 1, y, z, data))
			{
				x0 = 0.5f;
				full = false;
			}
		}
	}
	setShape(x0, y0, z0, x1, y1, z1);
	return full;
}

bool StairTile::setOuterPieceShape(LevelSource &level, int_t x, int_t y, int_t z)
{
	int_t data = level.getData(x, y, z);
	int_t facing = data & 3;
	float y0 = 0.5f, y1 = 1.0f;
	if ((data & 4) != 0)
	{
		y0 = 0.0f;
		y1 = 0.5f;
	}
	float x0 = 0.0f, x1 = 0.5f, z0 = 0.5f, z1 = 1.0f;
	bool corner = false;
	if (facing == 0)
	{
		int_t other = level.getTile(x - 1, y, z);
		int_t otherData = level.getData(x - 1, y, z);
		if (isStair(other) && (data & 4) == (otherData & 4))
		{
			int_t otherFacing = otherData & 3;
			if (otherFacing == 3 && !isSameStair(level, x, y, z - 1, data))
			{
				z0 = 0.0f;
				z1 = 0.5f;
				corner = true;
			}
			else if (otherFacing == 2 && !isSameStair(level, x, y, z + 1, data))
			{
				z0 = 0.5f;
				z1 = 1.0f;
				corner = true;
			}
		}
	}
	else if (facing == 1)
	{
		int_t other = level.getTile(x + 1, y, z);
		int_t otherData = level.getData(x + 1, y, z);
		if (isStair(other) && (data & 4) == (otherData & 4))
		{
			x0 = 0.5f;
			x1 = 1.0f;
			int_t otherFacing = otherData & 3;
			if (otherFacing == 3 && !isSameStair(level, x, y, z - 1, data))
			{
				z0 = 0.0f;
				z1 = 0.5f;
				corner = true;
			}
			else if (otherFacing == 2 && !isSameStair(level, x, y, z + 1, data))
			{
				z0 = 0.5f;
				z1 = 1.0f;
				corner = true;
			}
		}
	}
	else if (facing == 2)
	{
		int_t other = level.getTile(x, y, z - 1);
		int_t otherData = level.getData(x, y, z - 1);
		if (isStair(other) && (data & 4) == (otherData & 4))
		{
			z0 = 0.0f;
			z1 = 0.5f;
			int_t otherFacing = otherData & 3;
			if (otherFacing == 1 && !isSameStair(level, x - 1, y, z, data))
				corner = true;
			else if (otherFacing == 0 && !isSameStair(level, x + 1, y, z, data))
			{
				x0 = 0.5f;
				x1 = 1.0f;
				corner = true;
			}
		}
	}
	else if (facing == 3)
	{
		int_t other = level.getTile(x, y, z + 1);
		int_t otherData = level.getData(x, y, z + 1);
		if (isStair(other) && (data & 4) == (otherData & 4))
		{
			int_t otherFacing = otherData & 3;
			if (otherFacing == 1 && !isSameStair(level, x - 1, y, z, data))
				corner = true;
			else if (otherFacing == 0 && !isSameStair(level, x + 1, y, z, data))
			{
				x0 = 0.5f;
				x1 = 1.0f;
				corner = true;
			}
		}
	}
	if (corner)
		setShape(x0, y0, z0, x1, y1, z1);
	return corner;
}

void StairTile::addAABBs(Level &level, int_t x, int_t y, int_t z, AABB &bb, std::vector<AABB *> &aabbList)
{
	setBaseShape(level, x, y, z);
	Tile::addAABBs(level, x, y, z, bb, aabbList);
	bool full = setInnerPieceShape(level, x, y, z);
	Tile::addAABBs(level, x, y, z, bb, aabbList);
	if (full && setOuterPieceShape(level, x, y, z))
		Tile::addAABBs(level, x, y, z, bb, aabbList);
	setShape(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);
}

int_t StairTile::getTexture(Facing face, int_t data)
{
	(void)data;
	return modelTile.getTexture(face, modelData);
}

int_t StairTile::getTexture(Facing face)
{
	return modelTile.getTexture(face, modelData);
}

float StairTile::getBrightness(LevelSource &level, int_t x, int_t y, int_t z)
{
	return modelTile.getBrightness(level, x, y, z);
}

int_t StairTile::getRenderLayer()
{
	return modelTile.getRenderLayer();
}

float StairTile::getExplosionResistance(Entity *entity)
{
	return modelTile.getExplosionResistance(entity);
}

void StairTile::animateTick(Level &level, int_t x, int_t y, int_t z, Random &random)
{
	modelTile.animateTick(level, x, y, z, random);
}

void StairTile::attack(Level &level, int_t x, int_t y, int_t z, Player &player)
{
	modelTile.attack(level, x, y, z, player);
}

void StairTile::destroy(Level &level, int_t x, int_t y, int_t z, int_t data)
{
	modelTile.destroy(level, x, y, z, data);
}

void StairTile::onPlace(Level &level, int_t x, int_t y, int_t z)
{
	neighborChanged(level, x, y, z, 0);
	modelTile.onPlace(level, x, y, z);
}

void StairTile::onRemove(Level &level, int_t x, int_t y, int_t z)
{
	modelTile.onRemove(level, x, y, z);
}

void StairTile::stepOn(Level &level, int_t x, int_t y, int_t z, Entity &entity)
{
	modelTile.stepOn(level, x, y, z, entity);
}

void StairTile::tick(Level &level, int_t x, int_t y, int_t z, Random &random)
{
	modelTile.tick(level, x, y, z, random);
}

bool StairTile::use(Level &level, int_t x, int_t y, int_t z, Player &player)
{
	return modelTile.use(level, x, y, z, player);
}

bool StairTile::mayPlace(Level &level, int_t x, int_t y, int_t z)
{
	return modelTile.mayPlace(level, x, y, z);
}

int_t StairTile::getResourceCount(Random &random)
{
	(void)random;
	return 1;
}

int_t StairTile::getResource(int_t data, Random &random)
{
	(void)data;
	(void)random;
	return id;
}

int_t StairTile::getSpawnResourcesAuxValue(int_t data)
{
	(void)data;
	return 0;
}

void StairTile::setPlacedBy(Level &level, int_t x, int_t y, int_t z, Player &player)
{
	int_t rotation = Mth::floor(static_cast<double>(player.yRot * 4.0f / 360.0f) + 0.5) & 3;
	int_t upside = level.getData(x, y, z) & 4;
	if (rotation == 0)
		level.setData(x, y, z, 2 | upside);
	if (rotation == 1)
		level.setData(x, y, z, 1 | upside);
	if (rotation == 2)
		level.setData(x, y, z, 3 | upside);
	if (rotation == 3)
		level.setData(x, y, z, 0 | upside);
}

int_t StairTile::getPlacementData(Level &level, int_t x, int_t y, int_t z, Facing face, float clickX, float clickY, float clickZ, int_t data)
{
	(void)level; (void)x; (void)y; (void)z; (void)clickX; (void)clickZ;
	return face != Facing::DOWN && (face == Facing::UP || !(clickY > 0.5)) ? data : (data | 4);
}

HitResult StairTile::clip(Level &level, int_t x, int_t y, int_t z, Vec3 &from, Vec3 &to)
{
	HitResult hits[8];
	int_t data = level.getData(x, y, z);
	int_t facing = data & 3;
	bool upside = (data & 4) == 4;
	const int_t *skip = ROTATIONS[facing + (upside ? 4 : 0)];
	isCorner = true;
	for (int_t part = 0; part < 8; ++part)
	{
		cornerPart = part;
		hits[part] = Tile::clip(level, x, y, z, from, to);
	}
	isCorner = false;
	cornerPart = 0;
	updateShape(level, x, y, z);
	hits[skip[0]] = HitResult();
	hits[skip[1]] = HitResult();

	int_t best = -1;
	double bestDist = 0.0;
	for (int_t part = 0; part < 8; ++part)
	{
		if (hits[part].type == HitResult::Type::NONE || hits[part].pos == nullptr)
			continue;
		double dist = hits[part].pos->distanceToSqr(to);
		if (dist > bestDist)
		{
			best = part;
			bestDist = dist;
		}
	}
	return best >= 0 ? hits[best] : HitResult();
}

void StairTile::updateDefaultShape()
{
	setShape(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);
}
