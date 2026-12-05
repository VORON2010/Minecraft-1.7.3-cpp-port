#include "nbt/StringTag.h"
#include "util/Mth.h"
#include "java/Math.h"
#include "world/phys/Vec3.h"
#include "world/item/ItemInstance.h"
#include "world/item/Items.h"
#include "world/level/Level.h"
#include "world/item/enchantment/Enchantment.h"
#include "world/entity/player/InventoryPlayer.h"

#include "Facing.h"
#include "nbt/CompoundTag.h"
#include "nbt/ListTag.h"
#include "world/entity/Entity.h"
#include "world/entity/Mob.h"
#include "world/entity/player/Player.h"
#include "world/item/Item.h"
#include "world/level/tile/Tile.h"
#include "world/stats/StatList.h"

namespace
{

ItemInstanceReference::Snapshot snapshot(const ItemInstance &item)
{
	return {
		item.stackSize.load(std::memory_order_relaxed),
		item.itemID.load(std::memory_order_relaxed),
		item.itemDamage.load(std::memory_order_relaxed)
	};
}

}

ItemInstanceReference::ItemInstanceReference(const ItemInstance &item)
	: liveItem(&item), detachedItem(snapshot(item))
{
}

ItemInstanceReference::Snapshot ItemInstanceReference::get() const
{
	std::lock_guard<std::mutex> guard(lock);
	return liveItem == nullptr ? detachedItem : snapshot(*liveItem);
}

void ItemInstanceReference::detach(const ItemInstance &item)
{
	std::lock_guard<std::mutex> guard(lock);
	if (liveItem == &item)
	{
		detachedItem = snapshot(item);
		liveItem = nullptr;
	}
}

void ItemInstanceReference::move(const ItemInstance &from, const ItemInstance &to)
{
	std::lock_guard<std::mutex> guard(lock);
	if (liveItem == &from)
		liveItem = &to;
}

ItemInstance::ItemInstance(const ItemInstance &other)
	: stackSize(other.stackSize.load(std::memory_order_relaxed)),
	  itemID(other.itemID.load(std::memory_order_relaxed)),
	  itemDamage(other.itemDamage.load(std::memory_order_relaxed)), popTime(other.popTime), enchantments(other.enchantments), storedEnchantments(other.storedEnchantments), repairCost(other.repairCost), customName(other.customName), displayColor(other.displayColor), lore(other.lore), otherTag(other.otherTag)
{
}

ItemInstance::ItemInstance(ItemInstance &&other) noexcept
	: stackSize(other.stackSize.load(std::memory_order_relaxed)),
	  itemID(other.itemID.load(std::memory_order_relaxed)),
	  itemDamage(other.itemDamage.load(std::memory_order_relaxed)), popTime(other.popTime), enchantments(other.enchantments), storedEnchantments(other.storedEnchantments), repairCost(other.repairCost), customName(other.customName), displayColor(other.displayColor), lore(other.lore), otherTag(other.otherTag)
{
	moveJavaReference(other);
}

ItemInstance &ItemInstance::operator=(const ItemInstance &other)
{
	if (this == &other)
		return *this;
	detachJavaReference();
	stackSize.store(other.stackSize.load(std::memory_order_relaxed), std::memory_order_relaxed);
	itemID.store(other.itemID.load(std::memory_order_relaxed), std::memory_order_relaxed);
	itemDamage.store(other.itemDamage.load(std::memory_order_relaxed), std::memory_order_relaxed);
	popTime = other.popTime;
	copyTagFrom(other);
	return *this;
}

ItemInstance &ItemInstance::operator=(ItemInstance &&other) noexcept
{
	if (this == &other)
		return *this;
	detachJavaReference();
	stackSize.store(other.stackSize.load(std::memory_order_relaxed), std::memory_order_relaxed);
	itemID.store(other.itemID.load(std::memory_order_relaxed), std::memory_order_relaxed);
	itemDamage.store(other.itemDamage.load(std::memory_order_relaxed), std::memory_order_relaxed);
	popTime = other.popTime;
	copyTagFrom(other);
	moveJavaReference(other);
	return *this;
}

ItemInstance::~ItemInstance()
{
	detachJavaReference();
}

void ItemInstance::detachJavaReference()
{
	if (javaReference)
	{
		javaReference->detach(*this);
		javaReference.reset();
	}
}

void ItemInstance::moveJavaReference(ItemInstance &other)
{
	javaReference = std::move(other.javaReference);
	if (javaReference)
		javaReference->move(other, *this);
}

std::shared_ptr<const ItemInstanceReference> ItemInstance::retainReference() const
{
	if (!javaReference)
		javaReference = std::shared_ptr<ItemInstanceReference>(new ItemInstanceReference(*this));
	return javaReference;
}

ItemInstance::ItemInstance(int_t itemID) : ItemInstance(itemID, 1, 0)
{
}

ItemInstance::ItemInstance(int_t itemID, int_t count) : ItemInstance(itemID, count, 0)
{
}

ItemInstance::ItemInstance(int_t itemID, int_t count, int_t damage)
	: stackSize(count), itemID(itemID), itemDamage(damage)
{
}

ItemInstance::ItemInstance(CompoundTag &tag)
{
	load(tag);
}

Item *ItemInstance::getItem() const
{
	if (itemID < 0 || itemID >= static_cast<int_t>(Item::items.size()))
		return nullptr;
	return Item::items[itemID];
}

int_t ItemInstance::getMaxStackSize() const
{
	Item *item = getItem();
	if (item != nullptr)
		return item->getMaxStackSize();
	return 64;
}

int_t ItemInstance::getMaxDamage() const
{
	Item *item = getItem();
	if (item != nullptr)
		return item->getMaxDamage();
	return 0;
}

bool ItemInstance::getHasSubtypes() const
{
	return itemID >= 0 && itemID < static_cast<int_t>(Item::subtypeItems.size())
		&& Item::subtypeItems[itemID];
}

bool ItemInstance::isStackable() const
{
	return getMaxStackSize() > 1 && !isItemDamaged();
}

bool ItemInstance::isItemDamaged() const
{
	return getMaxDamage() > 0 && itemDamage > 0;
}

int_t ItemInstance::getIcon() const
{
	if (itemID >= 0 && itemID < static_cast<int_t>(Tile::tiles.size()) && Tile::tiles[itemID] != nullptr)
		return Tile::tiles[itemID]->getTexture(Facing::NORTH, itemDamage);
	Item *item = getItem();
	if (item != nullptr)
		return item->getIcon(*this);
	return 0;
}

float ItemInstance::getDestroySpeed(Tile &tile) const
{
	Item *item = getItem();
	if (item != nullptr)
		return item->getDestroySpeed(*this, tile);
	return 1.0f;
}

bool ItemInstance::canDestroySpecial(Tile &tile) const
{
	Item *item = getItem();
	if (item != nullptr)
		return item->canDestroySpecial(*this, tile);
	return true;
}

int_t ItemInstance::getAttackDamage(Entity &entity) const
{
	Item *item = getItem();
	if (item != nullptr)
		return item->getAttackDamage(*this, entity);
	return 1;
}

void ItemInstance::use(Level &level, Player &player)
{
	Item *item = getItem();
	if (item == nullptr)
		return;
	item->use(*this, level, player);
}

UseAnim ItemInstance::getUseAnimation() const
{
	Item *item = getItem();
	return item != nullptr ? item->getUseAnimation(*this) : UseAnim::NONE;
}

int_t ItemInstance::getUseDuration() const
{
	Item *item = getItem();
	return item != nullptr ? item->getUseDuration(*this) : 0;
}

void ItemInstance::useTimeDepleted(Level &level, Player &player)
{
	Item *item = getItem();
	if (item != nullptr)
		item->useTimeDepleted(*this, level, player);
}

void ItemInstance::releaseUsing(Level &level, Player &player, int_t remainingTime)
{
	Item *item = getItem();
	if (item != nullptr)
		item->releaseUsing(*this, level, player, remainingTime);
}

bool ItemInstance::useOn(Player &player, Level &level, int_t x, int_t y, int_t z, Facing face)
{
	return useOn(player, level, x, y, z, face, 0.5f, 0.5f, 0.5f);
}

bool ItemInstance::useOn(Player &player, Level &level, int_t x, int_t y, int_t z, Facing face, float clickX, float clickY, float clickZ)
{
	Item *item = getItem();
	if (item == nullptr)
		return false;
	bool used = item->useOnHit(*this, player, level, x, y, z, face, clickX, clickY, clickZ);
	if (used)
	{
		if (StatBase *stat = StatList::useItemStats[itemID])
			player.addStat(*stat, 1);
	}
	return used;
}

void ItemInstance::damageItem(int_t amount, Entity &entity)
{
	int_t maxDamage = getMaxDamage();
	if (maxDamage <= 0)
		return;
	if (amount > 0)
	{
		// 1.0 unbreaking: each point of wear can be skipped
		if (auto *holder = dynamic_cast<Player *>(&entity))
		{
			int_t bonus = EnchantmentHelper::getDigDurability(holder->inventory);
			if (bonus > 0 && holder->level.random.nextInt(bonus + 1) > 0)
				return;
		}
	}
	itemDamage += amount;
	if (itemDamage > maxDamage)
	{
		// 1.5.2 onBrokenItem: snap sound and item shards
		if (auto *mob = dynamic_cast<Mob *>(&entity))
		{
			Level &level = mob->level;
			level.playSoundAtEntity(*mob, u"random.break", 0.8f, 0.8f + level.random.nextFloat() * 0.4f);
			for (int_t i = 0; i < 5; ++i)
			{
				Vec3 *speed = Vec3::newTemp((mob->getRandom().nextFloat() - 0.5) * 0.1, Math::random() * 0.1 + 0.1, 0.0);
				speed->xRot(-mob->xRot * Mth::PI / 180.0f);
				speed->yRot(-mob->yRot * Mth::PI / 180.0f);
				Vec3 *pos = Vec3::newTemp((mob->getRandom().nextFloat() - 0.5) * 0.3, -mob->getRandom().nextFloat() * 0.6 - 0.3, 0.6);
				pos->xRot(-mob->xRot * Mth::PI / 180.0f);
				pos->yRot(-mob->yRot * Mth::PI / 180.0f);
				level.addParticle(u"iconcrack_" + String::toString(static_cast<int_t>(itemID)), pos->x + mob->x, pos->y + mob->y + mob->getHeadHeight(), pos->z + mob->z, speed->x, speed->y + 0.05, speed->z);
			}
		}
		if (auto *player = dynamic_cast<Player *>(&entity))
		{
			if (StatBase *stat = StatList::breakItemStats[itemID])
				player->addStat(*stat, 1);
		}
		stackSize--;
		if (stackSize < 0)
			stackSize = 0;
		itemDamage = 0;
	}
}

bool ItemInstance::hurtEnemy(Entity &target, Entity &attacker)
{
	Item *item = getItem();
	if (item == nullptr)
		return false;
	bool used = item->hurtEnemy(*this, target, attacker);
	if (used)
	{
		if (auto *player = dynamic_cast<Player *>(&attacker))
		{
			if (StatBase *stat = StatList::useItemStats[itemID])
				player->addStat(*stat, 1);
		}
	}
	return used;
}

void ItemInstance::saddleEntity(Mob &target)
{
	Item *item = getItem();
	if (item == nullptr)
		return;
	item->saddleEntity(*this, target);
}

bool ItemInstance::mineBlock(int_t tile, int_t x, int_t y, int_t z, Entity &miner)
{
	Item *item = getItem();
	if (item == nullptr)
		return false;
	bool used = item->mineBlock(*this, tile, x, y, z, miner);
	if (used)
	{
		if (auto *player = dynamic_cast<Player *>(&miner))
		{
			if (StatBase *stat = StatList::useItemStats[itemID])
				player->addStat(*stat, 1);
		}
	}
	return used;
}

void ItemInstance::onCrafted(Level &level, Player &player)
{
	if (StatBase *stat = StatList::craftItemStats[itemID])
		player.addStat(*stat, stackSize);
	Item *item = getItem();
	if (item != nullptr)
		item->onCreated(*this, level, player);
}

void ItemInstance::save(CompoundTag &tag) const
{
	tag.putShort(u"id", static_cast<short_t>(itemID));
	tag.putByte(u"Count", static_cast<byte_t>(stackSize));
	tag.putShort(u"Damage", static_cast<short_t>(itemDamage));
	bool hasOther = otherTag != nullptr && !otherTag->getTags().empty();
	if (!enchantments.empty() || !storedEnchantments.empty() || repairCost > 0 || !customName.empty() || displayColor >= 0 || !lore.empty() || hasOther)
	{
		auto toList = [](const std::vector<std::pair<short_t, short_t>> &values) {
			auto list = std::make_shared<ListTag>();
			for (const auto &e : values)
			{
				auto entry = std::make_shared<CompoundTag>();
				entry->putShort(u"id", e.first);
				entry->putShort(u"lvl", e.second);
				list->add(entry);
			}
			return list;
		};
		auto extra = std::make_shared<CompoundTag>();
		if (!enchantments.empty())
			extra->put(u"ench", toList(enchantments));
		if (!storedEnchantments.empty())
			extra->put(u"StoredEnchantments", toList(storedEnchantments));
		if (repairCost > 0)
			extra->putInt(u"RepairCost", repairCost);
		if (!customName.empty() || displayColor >= 0 || !lore.empty())
		{
			auto display = std::make_shared<CompoundTag>();
			if (!customName.empty())
				display->putString(u"Name", customName);
			if (displayColor >= 0)
				display->putInt(u"color", displayColor);
			if (!lore.empty())
			{
				auto lines = std::make_shared<ListTag>();
				for (const jstring &line : lore)
					lines->add(std::make_shared<StringTag>(line));
				display->put(u"Lore", lines);
			}
			extra->put(u"display", display);
		}
		if (hasOther)
			for (const auto &e : otherTag->getTags())
				extra->put(e.first, e.second);
		tag.put(u"tag", extra);
	}
}

void ItemInstance::load(CompoundTag &tag)
{
	itemID = tag.getShort(u"id");
	stackSize = tag.getByte(u"Count");
	itemDamage = tag.getShort(u"Damage");
	enchantments.clear();
	storedEnchantments.clear();
	repairCost = 0;
	customName.clear();
	displayColor = -1;
	lore.clear();
	otherTag = nullptr;
	if (tag.contains(u"tag"))
	{
		std::shared_ptr<CompoundTag> extra = tag.getCompound(u"tag");
		auto readList = [&](const jstring &name, std::vector<std::pair<short_t, short_t>> &out) {
			if (extra == nullptr || !extra->contains(name))
				return;
			std::shared_ptr<ListTag> list = extra->getList(name);
			for (int_t i = 0; list != nullptr && i < list->size(); ++i)
			{
				auto entry = std::dynamic_pointer_cast<CompoundTag>(list->get(i));
				if (entry != nullptr)
					out.emplace_back(entry->getShort(u"id"), entry->getShort(u"lvl"));
			}
		};
		readList(u"ench", enchantments);
		readList(u"StoredEnchantments", storedEnchantments);
		if (extra != nullptr && extra->contains(u"RepairCost"))
			repairCost = extra->getInt(u"RepairCost");
		if (extra != nullptr && extra->contains(u"display"))
		{
			std::shared_ptr<CompoundTag> display = extra->getCompound(u"display");
			if (display != nullptr && display->contains(u"Name"))
				customName = display->getString(u"Name");
			if (display != nullptr && display->contains(u"color"))
				displayColor = display->getInt(u"color");
			std::shared_ptr<ListTag> lines = display != nullptr && display->contains(u"Lore") ? display->getList(u"Lore") : nullptr;
			for (int_t i = 0; lines != nullptr && i < lines->size(); ++i)
				if (auto line = std::dynamic_pointer_cast<StringTag>(lines->get(i)))
					lore.push_back(line->data);
		}
		if (extra != nullptr)
		{
			for (const auto &e : extra->getTags())
			{
				if (e.first == u"ench" || e.first == u"StoredEnchantments" || e.first == u"RepairCost" || e.first == u"display")
					continue;
				if (otherTag == nullptr)
					otherTag = std::make_shared<CompoundTag>();
				otherTag->put(e.first, e.second);
			}
		}
	}
}

bool ItemInstance::isEnchantable() const
{
	// 1.0 ItemStack.isEnchantable: an enchantable item that has no enchantments yet
	Item *item = getItem();
	if (item != nullptr && item == Items::book)
		return stackSize == 1;
	if (item != nullptr && item == Items::enchantedBook)
		return false;
	return item != nullptr && item->getMaxStackSize() == 1 && item->getMaxDamage() > 0 && !isEnchanted();
}

bool ItemInstance::isFoil() const
{
	Item *item = getItem();
	return item != nullptr && item->isFoil(*this);
}

ItemInstance ItemInstance::remove(int_t count)
{
	stackSize -= count;
	ItemInstance taken(itemID, count, itemDamage);
	taken.copyTagFrom(*this);
	return taken;
}

bool ItemInstance::sameItem(const ItemInstance &other) const
{
	return itemID == other.itemID && itemDamage == other.itemDamage;
}

void ItemInstance::copyTagFrom(const ItemInstance &other)
{
	enchantments = other.enchantments;
	storedEnchantments = other.storedEnchantments;
	repairCost = other.repairCost;
	customName = other.customName;
	displayColor = other.displayColor;
	lore = other.lore;
	otherTag = other.otherTag;
}

bool ItemInstance::sameTag(const ItemInstance &other) const
{
	return enchantments == other.enchantments && storedEnchantments == other.storedEnchantments &&
		repairCost == other.repairCost && customName == other.customName && displayColor == other.displayColor && lore == other.lore &&
		(otherTag == other.otherTag || (otherTag != nullptr && other.otherTag != nullptr && otherTag->toString() == other.otherTag->toString())
			|| (otherTag == nullptr && other.otherTag->getTags().empty()) || (other.otherTag == nullptr && otherTag->getTags().empty()));
}
