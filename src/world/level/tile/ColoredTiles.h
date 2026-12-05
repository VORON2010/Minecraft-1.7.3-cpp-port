#pragma once

// цветное стекло и бетон: одна белая текстура, цвет по data (16 цветов красителей, как в 1.12)

#include "world/level/tile/GlassTile.h"
#include "world/level/tile/SandTile.h"

namespace DyeColors
{
	/// цвет стекла по data (0 белый ... 15 чёрный), 0xRRGGBB
	int_t glass(int_t data);
	/// цвет бетона по data
	int_t concrete(int_t data);
}

class StainedGlassTile : public GlassTile
{
public:
	StainedGlassTile(int_t id, int_t tex);

	int_t getRenderLayer() override;
	int_t getColor(LevelSource &level, int_t x, int_t y, int_t z) override;
	int_t getItemColor(int_t data) override;
	int_t getSpawnResourcesAuxValue(int_t data) override;
};

/// сухой бетон (1.12): падает как песок, у воды становится бетоном того же цвета.
/// текстура - подкрашенный гравий (зерно), своей клетки в атласе нет
class ConcretePowderTile : public SandTile
{
public:
	ConcretePowderTile(int_t id, int_t tex);

	int_t getColor(LevelSource &level, int_t x, int_t y, int_t z) override;
	int_t getItemColor(int_t data) override;
	int_t getSpawnResourcesAuxValue(int_t data) override;
	void onPlace(Level &level, int_t x, int_t y, int_t z) override;
	void neighborChanged(Level &level, int_t x, int_t y, int_t z, int_t tile) override;

private:
	bool hardenIfWet(Level &level, int_t x, int_t y, int_t z);
};

class ConcreteTile : public Tile
{
public:
	ConcreteTile(int_t id, int_t tex);

	int_t getColor(LevelSource &level, int_t x, int_t y, int_t z) override;
	int_t getItemColor(int_t data) override;
	int_t getSpawnResourcesAuxValue(int_t data) override;
};
