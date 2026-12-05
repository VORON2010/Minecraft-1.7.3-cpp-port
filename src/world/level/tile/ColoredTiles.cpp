#include "world/level/tile/ColoredTiles.h"

#include "world/level/LevelSource.h"
#include "world/level/material/Material.h"
#include "world/level/Level.h"
#include "world/level/material/LiquidMaterial.h"

namespace DyeColors
{
	int_t glass(int_t data)
	{
		static const int_t colors[16] = {
			0xF9FFFE, 0xF9801D, 0xC74EBD, 0x3AB3DA, 0xFED83D, 0x80C71F, 0xF38BAA, 0x474F52,
			0x9D9D97, 0x169C9C, 0x8932B8, 0x3C44AA, 0x835432, 0x5E7C16, 0xB02E26, 0x1D1D21
		};
		return colors[data & 15];
	}

	int_t concrete(int_t data)
	{
		static const int_t colors[16] = {
			0xCFD5D6, 0xE06100, 0xA9309F, 0x2389C6, 0xF1AF15, 0x5EA818, 0xD5658E, 0x36393D,
			0x7D7D73, 0x157788, 0x641F9C, 0x2C2E8F, 0x603B1F, 0x495B24, 0x8E2020, 0x080A0F
		};
		return colors[data & 15];
	}
}

StainedGlassTile::StainedGlassTile(int_t id, int_t tex) : GlassTile(id, tex, Material::glass, false)
{
}

int_t StainedGlassTile::getRenderLayer()
{
	return 1;
}

int_t StainedGlassTile::getColor(LevelSource &level, int_t x, int_t y, int_t z)
{
	return DyeColors::glass(level.getData(x, y, z));
}

int_t StainedGlassTile::getItemColor(int_t data)
{
	return DyeColors::glass(data);
}

int_t StainedGlassTile::getSpawnResourcesAuxValue(int_t data)
{
	return data;
}

namespace
{
	// гравий серый (~0.55): светлее цвет, чтобы порошок был близок к бетону по тону
	int_t powderColor(int_t data)
	{
		int_t c = DyeColors::concrete(data);
		auto lift = [](int_t v) { int_t r = v * 17 / 10 + 18; return r > 255 ? 255 : r; };
		return (lift((c >> 16) & 255) << 16) | (lift((c >> 8) & 255) << 8) | lift(c & 255);
	}
}

ConcretePowderTile::ConcretePowderTile(int_t id, int_t tex) : SandTile(id, tex)
{
}

int_t ConcretePowderTile::getColor(LevelSource &level, int_t x, int_t y, int_t z)
{
	return powderColor(level.getData(x, y, z));
}

int_t ConcretePowderTile::getItemColor(int_t data)
{
	return powderColor(data);
}

int_t ConcretePowderTile::getSpawnResourcesAuxValue(int_t data)
{
	return data;
}

bool ConcretePowderTile::hardenIfWet(Level &level, int_t x, int_t y, int_t z)
{
	static const int_t d[5][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 0, 1 }, { 0, 0, -1 }, { 0, 1, 0 } };
	for (const auto &o : d)
	{
		if (&level.getMaterial(x + o[0], y + o[1], z + o[2]) == &Material::water)
		{
			level.setTileAndData(x, y, z, Tile::concrete.id, level.getData(x, y, z));
			return true;
		}
	}
	return false;
}

void ConcretePowderTile::onPlace(Level &level, int_t x, int_t y, int_t z)
{
	if (!hardenIfWet(level, x, y, z))
		SandTile::onPlace(level, x, y, z);
}

void ConcretePowderTile::neighborChanged(Level &level, int_t x, int_t y, int_t z, int_t tile)
{
	if (!hardenIfWet(level, x, y, z))
		SandTile::neighborChanged(level, x, y, z, tile);
}

ConcreteTile::ConcreteTile(int_t id, int_t tex) : Tile(id, tex, Material::stone)
{
}

int_t ConcreteTile::getColor(LevelSource &level, int_t x, int_t y, int_t z)
{
	return DyeColors::concrete(level.getData(x, y, z));
}

int_t ConcreteTile::getItemColor(int_t data)
{
	return DyeColors::concrete(data);
}

int_t ConcreteTile::getSpawnResourcesAuxValue(int_t data)
{
	return data;
}
