#pragma once

#include "world/level/levelgen/feature/Feature.h"

// 1.5.2 GiantTreeFeature: большое дерево джунглей 2x2
class MegaTreeFeature : public Feature
{
	int_t baseHeight;
	int_t trunkType;
	int_t leafType;

	void placeLeaves(Level &level, int_t x, int_t z, int_t y, int_t radius, Random &random);

public:
	MegaTreeFeature(bool doUpdate, int_t baseHeight, int_t trunkType, int_t leafType)
		: Feature(doUpdate), baseHeight(baseHeight), trunkType(trunkType), leafType(leafType) {}

	bool place(Level &level, Random &random, int_t x, int_t y, int_t z) override;
};

// 1.5.2 BushFeature: куст из ствола и листвы
class GroundBushFeature : public Feature
{
	int_t trunkType;
	int_t leafType;

public:
	GroundBushFeature(int_t trunkType, int_t leafType) : trunkType(trunkType), leafType(leafType) {}

	bool place(Level &level, Random &random, int_t x, int_t y, int_t z) override;
};

// 1.5.2 VineFeature
class VinesFeature : public Feature
{
public:
	bool place(Level &level, Random &random, int_t x, int_t y, int_t z) override;
};

// 1.5.2 DesertWellFeature
class DesertWellFeature : public Feature
{
public:
	bool place(Level &level, Random &random, int_t x, int_t y, int_t z) override;
};
