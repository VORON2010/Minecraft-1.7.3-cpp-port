#pragma once

#include "world/level/levelgen/feature/Feature.h"

// 1.5.2 TreeFeature: обычный дуб, в джунглях - высокое дерево с лианами и какао
class TreeFeature : public Feature
{
	int_t baseHeight;
	int_t trunkType;
	int_t leafType;
	bool addJungleFeatures;

	void addVine(Level &level, int_t x, int_t y, int_t z, int_t data);

public:
	explicit TreeFeature(bool doUpdate = false) : TreeFeature(doUpdate, 4, 0, 0, false) {}
	TreeFeature(bool doUpdate, int_t baseHeight, int_t trunkType, int_t leafType, bool addJungleFeatures)
		: Feature(doUpdate), baseHeight(baseHeight), trunkType(trunkType), leafType(leafType), addJungleFeatures(addJungleFeatures) {}

	bool place(Level &level, Random &random, int_t x, int_t y, int_t z) override;
};
