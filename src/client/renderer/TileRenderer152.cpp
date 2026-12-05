// 1.5.2: world rendering of the blocks from 1.2-1.4.7 (1.4.7 BlockRenderer)
#include "client/renderer/TileRenderer.h"

#include "client/renderer/Tesselator.h"
#include <utility>
#include "world/level/Level.h"
#include "world/level/tile/CactusTile.h"
#include "world/level/tile/CocoaTile.h"
#include "world/level/tile/DeadBushTile.h"
#include "world/level/tile/DirtTile.h"
#include "world/level/tile/FlowerTile.h"
#include "world/level/tile/GlassTile.h"
#include "world/level/tile/MushroomTile.h"
#include "world/level/tile/SaplingTile.h"
#include "world/level/tile/TallGrassTile.h"
#include "world/level/tile/Tile.h"
#include "world/level/tile/WallTile.h"

bool TileRenderer::tesselateLogInWorld(Tile &tt, int_t x, int_t y, int_t z)
{
	// 1.4.7 tesselateAxisBlock: bark turns with the log
	int_t axis = level->getData(x, y, z) & 12;
	if (axis == 4)
	{
		northFlip = FLIP_CW;
		southFlip = FLIP_CW;
		upFlip = FLIP_CW;
		downFlip = FLIP_CW;
	}
	else if (axis == 8)
	{
		westFlip = FLIP_CW;
		eastFlip = FLIP_CW;
	}
	bool result = tesselateBlockInWorld(tt, x, y, z);
	northFlip = southFlip = eastFlip = westFlip = upFlip = downFlip = FLIP_NONE;
	return result;
}

bool TileRenderer::tesselateWallInWorld(Tile &tt, int_t x, int_t y, int_t z)
{
	WallTile &wall = static_cast<WallTile &>(tt);
	bool west = wall.connectsTo(*level, x - 1, y, z);
	bool east = wall.connectsTo(*level, x + 1, y, z);
	bool north = wall.connectsTo(*level, x, y, z - 1);
	bool south = wall.connectsTo(*level, x, y, z + 1);
	bool alongZ = north && south && !west && !east;
	bool alongX = !north && !south && west && east;
	bool airAbove = level->getTile(x, y + 1, z) == 0;
	if ((alongZ || alongX) && airAbove)
	{
		if (alongZ)
			tt.setShape(0.3125f, 0.0f, 0.0f, 0.6875f, 0.8125f, 1.0f);
		else
			tt.setShape(0.0f, 0.0f, 0.3125f, 1.0f, 0.8125f, 0.6875f);
		tesselateBlockInWorld(tt, x, y, z);
	}
	else
	{
		tt.setShape(0.25f, 0.0f, 0.25f, 0.75f, 1.0f, 0.75f);
		tesselateBlockInWorld(tt, x, y, z);
		if (west)
		{
			tt.setShape(0.0f, 0.0f, 0.3125f, 0.25f, 0.8125f, 0.6875f);
			tesselateBlockInWorld(tt, x, y, z);
		}
		if (east)
		{
			tt.setShape(0.75f, 0.0f, 0.3125f, 1.0f, 0.8125f, 0.6875f);
			tesselateBlockInWorld(tt, x, y, z);
		}
		if (north)
		{
			tt.setShape(0.3125f, 0.0f, 0.0f, 0.6875f, 0.8125f, 0.25f);
			tesselateBlockInWorld(tt, x, y, z);
		}
		if (south)
		{
			tt.setShape(0.3125f, 0.0f, 0.75f, 0.6875f, 0.8125f, 1.0f);
			tesselateBlockInWorld(tt, x, y, z);
		}
	}
	tt.updateShape(*level, x, y, z);
	return true;
}

void TileRenderer::tesselateCrossTexture(Tile &tt, int_t data, double x, double y, double z, float scale)
{
	// 1.4.7 tesselateCross with a scale (plants in a pot)
	Tesselator &t = Tesselator::instance;
	int_t tex = tt.getTexture(Facing::DOWN, data);
	if (fixedTexture >= 0)
		tex = fixedTexture;
	int_t xt = (tex & 15) << 4;
	int_t yt = tex & ~15;
	double u0 = xt / 256.0;
	double u1 = (xt + 15.99) / 256.0;
	double v0 = yt / 256.0;
	double v1 = (yt + 15.99) / 256.0;
	double r = 0.45 * scale;
	double x0 = x + 0.5 - r;
	double x1 = x + 0.5 + r;
	double z0 = z + 0.5 - r;
	double z1 = z + 0.5 + r;
	t.vertexUV(x0, y + scale, z0, u0, v0);
	t.vertexUV(x0, y + 0.0, z0, u0, v1);
	t.vertexUV(x1, y + 0.0, z1, u1, v1);
	t.vertexUV(x1, y + scale, z1, u1, v0);
	t.vertexUV(x1, y + scale, z1, u0, v0);
	t.vertexUV(x1, y + 0.0, z1, u0, v1);
	t.vertexUV(x0, y + 0.0, z0, u1, v1);
	t.vertexUV(x0, y + scale, z0, u1, v0);
	t.vertexUV(x0, y + scale, z1, u0, v0);
	t.vertexUV(x0, y + 0.0, z1, u0, v1);
	t.vertexUV(x1, y + 0.0, z0, u1, v1);
	t.vertexUV(x1, y + scale, z0, u1, v0);
	t.vertexUV(x1, y + scale, z0, u0, v0);
	t.vertexUV(x1, y + 0.0, z0, u0, v1);
	t.vertexUV(x0, y + 0.0, z1, u1, v1);
	t.vertexUV(x0, y + scale, z1, u1, v0);
}

bool TileRenderer::tesselateFlowerPotInWorld(Tile &tt, int_t x, int_t y, int_t z)
{
	tesselateBlockInWorld(tt, x, y, z);
	Tesselator &t = Tesselator::instance;
	float br = tt.getBrightness(*level, x, y, z);
	int_t col = tt.getColor(*level, x, y, z);
	float r = ((col >> 16) & 0xFF) / 255.0f;
	float g = ((col >> 8) & 0xFF) / 255.0f;
	float b = (col & 0xFF) / 255.0f;
	t.color(br * r, br * g, br * b);

	// the inner walls and the earth
	int_t tex = tt.getTexture(Facing::DOWN);
	float inset = 0.1865f;
	renderEast(tt, x - 0.5f + inset, y, z, tex);
	renderWest(tt, x + 0.5f - inset, y, z, tex);
	renderSouth(tt, x, y, z - 0.5f + inset, tex);
	renderNorth(tt, x, y, z + 0.5f - inset, tex);
	renderFaceDown(tt, x, y - 0.5f + inset + 0.1875f, z, Tile::dirt.tex);

	int_t data = level->getData(x, y, z);
	if (data == 0)
		return true;

	Tile *plant = nullptr;
	switch (data)
	{
	case 1: plant = &Tile::rose; break;
	case 2: plant = &Tile::flower; break;
	case 7: plant = &Tile::redMushroom; break;
	case 8: plant = &Tile::brownMushroom; break;
	default: break;
	}

	t.addOffset(0.0f, 4.0f / 16.0f, 0.0f);
	if (plant != nullptr)
		tesselateInWorld(*plant, x, y, z);
	else if (data == 9)
	{
		bool oldNoCulling = noCulling;
		noCulling = true;
		float half = 0.125f;
		for (int_t i = 0; i < 3; ++i)
		{
			Tile::cactus.setShape(0.5f - half, i * 0.25f, 0.5f - half, 0.5f + half, (i + 1) * 0.25f, 0.5f + half);
			tesselateBlockInWorld(Tile::cactus, x, y, z);
		}
		noCulling = oldNoCulling;
		Tile::cactus.updateDefaultShape();
	}
	else if (data >= 3 && data <= 6)
	{
		static const int_t saplings[4] = {0, 1, 2, 3};
		t.color(br, br, br);
		tesselateCrossTexture(Tile::sapling, saplings[data - 3], x, y, z, 0.75f);
	}
	else if (data == 11)
	{
		int_t grass = Tile::tallGrass.getColor(*level, x, y, z);
		t.color(br * ((grass >> 16) & 0xFF) / 255.0f, br * ((grass >> 8) & 0xFF) / 255.0f, br * (grass & 0xFF) / 255.0f);
		tesselateCrossTexture(Tile::tallGrass, 2, x, y, z, 0.75f);
	}
	else if (data == 10)
	{
		t.color(br, br, br);
		tesselateCrossTexture(Tile::deadBush, 2, x, y, z, 0.75f);
	}
	t.addOffset(0.0f, -4.0f / 16.0f, 0.0f);
	return true;
}

bool TileRenderer::tesselateCocoaInWorld(Tile &tt, int_t x, int_t y, int_t z)
{
	Tesselator &t = Tesselator::instance;
	float br = tt.getBrightness(*level, x, y, z);
	t.color(br, br, br);
	int_t data = level->getData(x, y, z);
	int_t tex = tt.getTexture(Facing::UP, data);
	if (fixedTexture >= 0)
		tex = fixedTexture;
	int_t facing = CocoaTile::getFacing(data);
	int_t age = CocoaTile::getAge(data);
	tex = tex + 2 - age;
	int_t width = 4 + age * 2;
	int_t height = 5 + age * 2;
	int_t xt = (tex & 15) << 4;
	int_t yt = tex & ~15;
	double u0 = (xt + (15.0 - width)) / 256.0;
	double u1 = (xt + 15.0 - 0.01) / 256.0;
	double v0 = (yt + 4.0) / 256.0;
	double v1 = (yt + 4.0 + height - 0.01) / 256.0;
	double ox = 0.0, oz = 0.0;
	switch (facing)
	{
	case 0: ox = 8.0 - width / 2; oz = 15.0 - width; break;
	case 1: ox = 1.0; oz = 8.0 - width / 2; break;
	case 2: ox = 8.0 - width / 2; oz = 1.0; break;
	case 3: ox = 15.0 - width; oz = 8.0 - width / 2; break;
	}
	double x0 = x + ox / 16.0;
	double x1 = x + (ox + width) / 16.0;
	double y0 = y + (12.0 - height) / 16.0;
	double y1 = y + 0.75;
	double z0 = z + oz / 16.0;
	double z1 = z + (oz + width) / 16.0;
	t.vertexUV(x0, y0, z0, u0, v1);
	t.vertexUV(x0, y0, z1, u1, v1);
	t.vertexUV(x0, y1, z1, u1, v0);
	t.vertexUV(x0, y1, z0, u0, v0);
	t.vertexUV(x1, y0, z1, u0, v1);
	t.vertexUV(x1, y0, z0, u1, v1);
	t.vertexUV(x1, y1, z0, u1, v0);
	t.vertexUV(x1, y1, z1, u0, v0);
	t.vertexUV(x1, y0, z0, u0, v1);
	t.vertexUV(x0, y0, z0, u1, v1);
	t.vertexUV(x0, y1, z0, u1, v0);
	t.vertexUV(x1, y1, z0, u0, v0);
	t.vertexUV(x0, y0, z1, u0, v1);
	t.vertexUV(x1, y0, z1, u1, v1);
	t.vertexUV(x1, y1, z1, u1, v0);
	t.vertexUV(x0, y1, z1, u0, v0);

	int_t topSize = width;
	if (age >= 2)
		topSize = width - 1;
	u0 = xt / 256.0;
	u1 = (xt + topSize - 0.01) / 256.0;
	v0 = yt / 256.0;
	v1 = (yt + topSize - 0.01) / 256.0;
	t.vertexUV(x0, y1, z1, u0, v1);
	t.vertexUV(x1, y1, z1, u1, v1);
	t.vertexUV(x1, y1, z0, u1, v0);
	t.vertexUV(x0, y1, z0, u0, v0);
	t.vertexUV(x0, y0, z0, u0, v0);
	t.vertexUV(x1, y0, z0, u1, v0);
	t.vertexUV(x1, y0, z1, u1, v1);
	t.vertexUV(x0, y0, z1, u0, v1);

	// the stalk
	u0 = (xt + 12) / 256.0;
	u1 = (xt + 16 - 0.01) / 256.0;
	v0 = yt / 256.0;
	v1 = (yt + 4 - 0.01) / 256.0;
	ox = 8.0;
	oz = 0.0;
	switch (facing)
	{
	case 0:
		ox = 8.0;
		oz = 12.0;
		std::swap(u0, u1);
		break;
	case 1:
		ox = 0.0;
		oz = 8.0;
		break;
	case 2:
		ox = 8.0;
		oz = 0.0;
		break;
	case 3:
		ox = 12.0;
		oz = 8.0;
		std::swap(u0, u1);
		break;
	}
	x0 = x + ox / 16.0;
	x1 = x + (ox + 4.0) / 16.0;
	y0 = y + 0.75;
	y1 = y + 1.0;
	z0 = z + oz / 16.0;
	z1 = z + (oz + 4.0) / 16.0;
	if (facing == 2 || facing == 0)
	{
		t.vertexUV(x0, y0, z0, u1, v1);
		t.vertexUV(x0, y0, z1, u0, v1);
		t.vertexUV(x0, y1, z1, u0, v0);
		t.vertexUV(x0, y1, z0, u1, v0);
		t.vertexUV(x0, y0, z1, u0, v1);
		t.vertexUV(x0, y0, z0, u1, v1);
		t.vertexUV(x0, y1, z0, u1, v0);
		t.vertexUV(x0, y1, z1, u0, v0);
	}
	else
	{
		t.vertexUV(x1, y0, z0, u0, v1);
		t.vertexUV(x0, y0, z0, u1, v1);
		t.vertexUV(x0, y1, z0, u1, v0);
		t.vertexUV(x1, y1, z0, u0, v0);
		t.vertexUV(x0, y0, z0, u1, v1);
		t.vertexUV(x1, y0, z0, u0, v1);
		t.vertexUV(x1, y1, z0, u0, v0);
		t.vertexUV(x0, y1, z0, u1, v0);
	}
	return true;
}

bool TileRenderer::tesselateBeaconInWorld(Tile &tt, int_t x, int_t y, int_t z)
{
	// 1.5.2 tesselateBeacon
	const float base = 0.1875f;
	// the crack overlay keeps its own texture
	int_t oldFixed = fixedTexture;
	auto pick = [oldFixed](int_t tex) { return oldFixed >= 0 ? oldFixed : tex; };
	fixedTexture = pick(Tile::obsidian.tex);
	tt.setShape(0.125f, 0.00625f, 0.125f, 0.875f, base, 0.875f);
	tesselateBlockInWorld(tt, x, y, z);
	fixedTexture = pick(Tile::glass.tex);
	tt.setShape(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);
	tesselateBlockInWorld(tt, x, y, z);
	fixedTexture = pick(tt.tex);
	tt.setShape(0.1875f, base, 0.1875f, 0.8125f, 0.875f, 0.8125f);
	tesselateBlockInWorld(tt, x, y, z);
	fixedTexture = oldFixed;
	tt.setShape(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);
	return true;
}
