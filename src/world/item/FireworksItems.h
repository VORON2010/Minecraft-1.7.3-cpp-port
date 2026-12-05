#pragma once

#include <vector>

#include "world/item/Item.h"

class CompoundTag;

// 1.5.2 FireworksItem: the rocket
class FireworksItem : public Item
{
public:
	explicit FireworksItem(int_t baseId) : Item(baseId) {}

	bool useOnHit(ItemInstance &stack, Player &player, Level &level, int_t x, int_t y, int_t z, Facing face, float clickX, float clickY, float clickZ) const override;
	void appendHoverText(const ItemInstance &stack, std::vector<jstring> &lines) const override;
};

// 1.5.2 FireworksChargeItem: the star, second layer tinted by its colours
class FireworksChargeItem : public Item
{
public:
	// DyeItem.COLORS
	static const int_t DYE_COLORS[16];
	static const char16_t *const DYE_KEYS[16];

	explicit FireworksChargeItem(int_t baseId) : Item(baseId) {}

	bool hasMultipleLayers() const override { return true; }
	int_t getLayerIcon(const ItemInstance &stack, int_t layer) const override;
	int_t getLayerColor(const ItemInstance &stack, int_t layer) const override;
	void appendHoverText(const ItemInstance &stack, std::vector<jstring> &lines) const override;

	static void addExplosionInfo(const CompoundTag &explosion, std::vector<jstring> &lines);
};
