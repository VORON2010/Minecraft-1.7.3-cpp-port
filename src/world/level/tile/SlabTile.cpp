#include "world/level/tile/SlabTile.h"
#include "world/level/Level.h"
#include "world/level/LevelSource.h"
#include "world/level/tile/WoodTile.h"

namespace
{
	constexpr int_t STONE_SIDE_TEXTURE = 5;
	constexpr int_t STONE_TOP_TEXTURE = 6;
	constexpr int_t SANDSTONE_SIDE_TEXTURE = 192;
	constexpr int_t SANDSTONE_TOP_TEXTURE = 176;
	constexpr int_t SANDSTONE_BOTTOM_TEXTURE = 208;
	constexpr int_t WOOD_TEXTURE = 4;
	constexpr int_t COBBLESTONE_TEXTURE = 16;

	void neighbourOf(int_t &x, int_t &y, int_t &z, Facing face)
	{
		switch (face)
		{
		case Facing::DOWN: y--; break;
		case Facing::UP: y++; break;
		case Facing::NORTH: z--; break;
		case Facing::SOUTH: z++; break;
		case Facing::WEST: x--; break;
		case Facing::EAST: x++; break;
		default: break;
		}
	}

	Facing opposite(Facing face)
	{
		switch (face)
		{
		case Facing::DOWN: return Facing::UP;
		case Facing::UP: return Facing::DOWN;
		case Facing::NORTH: return Facing::SOUTH;
		case Facing::SOUTH: return Facing::NORTH;
		case Facing::WEST: return Facing::EAST;
		case Facing::EAST: return Facing::WEST;
		default: return face;
		}
	}
}

SlabTile::SlabTile(int_t id, bool fullBlock) : SlabTile(id, fullBlock, Material::stone)
{
}

SlabTile::SlabTile(int_t id, bool fullBlock, const Material &material) : Tile(id, STONE_TOP_TEXTURE, material)
{
	this->fullBlock = fullBlock;
	updateDefaultShape();
	updateCachedProperties();
	setLightBlock(255);
}

bool SlabTile::isSingleSlab(int_t id)
{
	return id == 44 || id == 126;
}

int_t SlabTile::singleId() const
{
	return 44;
}

int_t SlabTile::doubleId() const
{
	return 43;
}

int_t SlabTile::getTexture(Facing face, int_t data)
{
	int_t kind = data & 7;
	if (fullBlock && (data & TOP_SLOT_BIT) != 0)
		face = Facing::UP;
	switch (kind)
	{
	case 0:
		return (face == Facing::UP || face == Facing::DOWN) ? STONE_TOP_TEXTURE : STONE_SIDE_TEXTURE;
	case 1:
		if (face == Facing::DOWN)
			return SANDSTONE_BOTTOM_TEXTURE;
		if (face == Facing::UP)
			return SANDSTONE_TOP_TEXTURE;
		return SANDSTONE_SIDE_TEXTURE;
	case 2:
		return WOOD_TEXTURE;
	case 3:
		return COBBLESTONE_TEXTURE;
	case 4:
		return 7; // bricks
	case 5:
		return 54; // stone bricks
	case 6:
		return 224; // 1.4 nether brick
	default:
		return STONE_TOP_TEXTURE;
	}
}

bool SlabTile::isCubeShaped()
{
	return fullBlock;
}

bool SlabTile::isSolidRender()
{
	return fullBlock;
}

void SlabTile::updateShape(LevelSource &level, int_t x, int_t y, int_t z)
{
	if (fullBlock)
		setShape(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);
	else if ((level.getData(x, y, z) & TOP_SLOT_BIT) != 0)
		setShape(0.0f, 0.5f, 0.0f, 1.0f, 1.0f, 1.0f);
	else
		setShape(0.0f, 0.0f, 0.0f, 1.0f, 0.5f, 1.0f);
}

void SlabTile::addAABBs(Level &level, int_t x, int_t y, int_t z, AABB &bb, std::vector<AABB *> &aabbList)
{
	updateShape(level, x, y, z);
	Tile::addAABBs(level, x, y, z, bb, aabbList);
}

int_t SlabTile::getPlacementData(Level &level, int_t x, int_t y, int_t z, Facing face, float clickX, float clickY, float clickZ, int_t data)
{
	(void)level; (void)x; (void)y; (void)z; (void)clickX; (void)clickZ;
	if (fullBlock)
		return data;
	return face != Facing::DOWN && (face == Facing::UP || !(clickY > 0.5f)) ? data : (data | TOP_SLOT_BIT);
}

// x, y, z are the neighbour the face looks at
bool SlabTile::shouldRenderFace(LevelSource &level, int_t x, int_t y, int_t z, Facing face)
{
	if (fullBlock)
		return Tile::shouldRenderFace(level, x, y, z, face);
	if (face != Facing::UP && face != Facing::DOWN && !Tile::shouldRenderFace(level, x, y, z, face))
		return false;
	int_t sx = x, sy = y, sz = z;
	neighbourOf(sx, sy, sz, opposite(face));
	bool top = (level.getData(sx, sy, sz) & TOP_SLOT_BIT) != 0;
	if (top)
	{
		if (face == Facing::DOWN)
			return true;
		if (face == Facing::UP && Tile::shouldRenderFace(level, x, y, z, face))
			return true;
		return !isSingleSlab(level.getTile(x, y, z)) || (level.getData(x, y, z) & TOP_SLOT_BIT) == 0;
	}
	if (face == Facing::UP)
		return true;
	if (face == Facing::DOWN && Tile::shouldRenderFace(level, x, y, z, face))
		return true;
	return !isSingleSlab(level.getTile(x, y, z)) || (level.getData(x, y, z) & TOP_SLOT_BIT) != 0;
}

int_t SlabTile::getResourceCount(Random &random)
{
	(void)random;
	return fullBlock ? 2 : 1;
}

int_t SlabTile::getResource(int_t data, Random &random)
{
	(void)data;
	(void)random;
	return singleId();
}

int_t SlabTile::getSpawnResourcesAuxValue(int_t data)
{
	return data & 7;
}

jstring SlabTile::getDescriptionIdForData(int_t data)
{
	static const char16_t *const names[] = {u"stone", u"sand", u"wood", u"cobble", u"brick", u"smoothStoneBrick", u"netherBrick", u"quartz"};
	return descriptionId + u"." + names[data & 7];
}

void SlabTile::updateDefaultShape()
{
	if (fullBlock)
		setShape(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);
	else
		setShape(0.0f, 0.0f, 0.0f, 1.0f, 0.5f, 1.0f);
}

WoodSlabTile::WoodSlabTile(int_t id, bool fullBlock) : SlabTile(id, fullBlock, Material::wood)
{
	tex = WOOD_TEXTURE;
}

// planks of the same kind (WoodTile)
int_t WoodSlabTile::getTexture(Facing face, int_t data)
{
	return Tile::wood.getTexture(face, data & 7);
}

jstring WoodSlabTile::getDescriptionIdForData(int_t data)
{
	static const char16_t *const names[] = {u"oak", u"spruce", u"birch", u"jungle"};
	int_t kind = data & 7;
	if (kind > 3)
		kind = 0;
	return descriptionId + u"." + names[kind];
}

int_t WoodSlabTile::singleId() const
{
	return 126;
}

int_t WoodSlabTile::doubleId() const
{
	return 125;
}
