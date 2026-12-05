#pragma once

#include <array>
#include <vector>

#include "java/String.h"
#include "java/Type.h"
#include "java/Random.h"
#include "Facing.h"
#include "world/item/UseAnim.h"

class ItemInstance;
class Tile;
class Entity;
class Mob;
class Player;
class Level;

class Item
{
public:
	static std::array<Item *, 32000> items;
	static std::array<bool, 32000> subtypeItems;

protected:
	static Random itemRandom;

private:
	int_t baseId = 0;
	int_t shiftedIndex = 0;
	int_t maxStackSize = 64;
	jstring descriptionId;
	Item *containerItem = nullptr;

public:
	explicit Item(int_t baseId);
	virtual ~Item() {}

	int_t getShiftedIndex() const { return shiftedIndex; }
	int_t getMaxStackSize() const { return maxStackSize; }
	int_t getMaxDamage() const { return maxDamage; }
	bool getHasSubtypes() const { return subtypeItems[shiftedIndex]; }
	const jstring &getDescriptionId() const { return descriptionId; }

	Item &setMaxStackSize(int_t size);
	Item &setMaxDamage(int_t damage);
	Item &setHasSubtypes(bool value);
	Item &setIconIndex(int_t icon);
	Item &setDescriptionId(const jstring &id);
	Item &setContainerItem(Item &item);
	bool hasContainerItem() const { return containerItem != nullptr; }
	Item *getContainerItem() const { return containerItem; }

	virtual int_t getIcon(const ItemInstance &stack) const;


	protected:
		int_t iconIndex = 0;
		int_t maxDamage = 0;

	public:
	virtual jstring getDescriptionId(const ItemInstance &stack) const;
	virtual float getDestroySpeed(const ItemInstance &stack, Tile &tile) const;
	virtual bool canDestroySpecial(const ItemInstance &stack, Tile &tile) const;
	virtual int_t getAttackDamage(const ItemInstance &stack, Entity &entity) const;
	virtual void use(ItemInstance &stack, Level &level, Player &player) const;
	virtual bool useOn(ItemInstance &stack, Player &player, Level &level, int_t x, int_t y, int_t z, Facing face) const;
	// 1.5.2 useOn with the hit point inside the clicked block; by default the old one
	virtual bool useOnHit(ItemInstance &stack, Player &player, Level &level, int_t x, int_t y, int_t z, Facing face, float clickX, float clickY, float clickZ) const
	{
		(void)clickX; (void)clickY; (void)clickZ;
		return useOn(stack, player, level, x, y, z, face);
	}
	virtual bool hurtEnemy(ItemInstance &stack, Entity &target, Entity &attacker) const;
	virtual void saddleEntity(ItemInstance &stack, Mob &target) const;
	virtual bool mineBlock(ItemInstance &stack, int_t tile, int_t x, int_t y, int_t z, Entity &miner) const;
	virtual bool isFull3D() const { return false; }
	virtual bool shouldRotateAroundWhenRendering() const { return false; }
	virtual void onUpdate(ItemInstance &stack, Level &level, Entity &entity, int_t slot, bool isHeld);
	virtual void onCreated(ItemInstance &stack, Level &level, Player &player);

	virtual UseAnim getUseAnimation(const ItemInstance &stack) const { (void)stack; return UseAnim::NONE; }
	virtual int_t getUseDuration(const ItemInstance &stack) const { (void)stack; return 0; }
	// called when the use timer runs out (food eaten, potion drunk)
	virtual void useTimeDepleted(ItemInstance &stack, Level &level, Player &player) const { (void)stack; (void)level; (void)player; }
	// called when right click is released early (bow shot)
	virtual void releaseUsing(ItemInstance &stack, Level &level, Player &player, int_t remainingTime) const { (void)stack; (void)level; (void)player; (void)remainingTime; }

	// 1.0: tint for the item icon (potions)
	virtual int_t getColor(int_t data) const { (void)data; return 0xFFFFFF; }
	// 1.4.7 requiresMultipleRenderPasses / getSprite(data, pass) / getColor(stack, pass):
	// layer 0 is drawn first, layer 1 over it, each with its own tint
	virtual bool hasMultipleLayers() const { return false; }
	virtual int_t getLayerIcon(const ItemInstance &stack, int_t layer) const;
	virtual int_t getLayerColor(const ItemInstance &stack, int_t layer) const;
	// 1.0 getName(stack): a full display name, empty means "translate the description id"
	virtual jstring getHoverName(const ItemInstance &stack) const { (void)stack; return u""; }
	// 1.0 addHoverText: extra tooltip lines (potion effects, enchantments)
	virtual void appendHoverText(const ItemInstance &stack, std::vector<jstring> &lines) const { (void)stack; (void)lines; }
	// 1.5.2 Rarity as its colour code: 15 common, 14 uncommon, 11 rare, 13 epic
	virtual int_t getRarity(const ItemInstance &stack) const;
	// 1.0 hasEnchantmentGlint
	virtual bool isFoil(const ItemInstance &stack) const;
	// 1.0 getEnchantability: 0 means the enchanting table refuses it
	virtual int_t getEnchantmentValue() const { return 0; }
	// 1.4.7 isRepairable: the material that repairs this item on an anvil
	virtual bool isValidRepairItem(const ItemInstance &stack, const ItemInstance &material) const { (void)stack; (void)material; return false; }

	// 1.0 potion ingredient formula (see PotionBrewing)
	Item &setPotionBrewingFormula(const jstring &formula) { potionBrewingFormula = formula; return *this; }
	bool hasPotionBrewingFormula() const { return !potionBrewingFormula.empty(); }
	const jstring &getPotionBrewingFormula() const { return potionBrewingFormula; }

private:
	jstring potionBrewingFormula;
};
