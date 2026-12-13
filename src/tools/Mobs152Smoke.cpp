#include "tools/Mobs152Smoke.h"

#include <iostream>
#include <memory>

#include "Facing.h"
#include "java/File.h"
#include "nbt/CompoundTag.h"
#include "world/entity/EntityIO.h"
#include "world/entity/ambient/Bat.h"
#include "world/entity/boss/Wither.h"
#include "world/entity/effect/MobEffect.h"
#include "world/entity/monster/Creeper.h"
#include "world/entity/monster/Skeleton.h"
#include "world/entity/monster/Witch.h"
#include "world/entity/animal/Pig.h"
#include "world/entity/player/Player.h"
#include "world/entity/projectile/EntityArrow.h"
#include "world/entity/projectile/WitherSkull.h"
#include "world/item/Item.h"
#include "world/item/ItemBow.h"
#include "world/item/ItemInstance.h"
#include "world/item/Items.h"
#include "world/item/SkullItem.h"
#include "world/item/enchantment/Enchantment.h"
#include "world/level/Level.h"
#include "world/level/tile/AllTiles.h"
#include "world/stats/StatList.h"

namespace
{
	bool expect(bool condition, const char *message)
	{
		if (!condition)
			std::cerr << "FAIL: " << message << std::endl;
		return condition;
	}

	struct TestPlayer : public Player
	{
		using Player::Player;
	};

	void platform(Level &level, int_t x0, int_t z0, int_t x1, int_t z1, int_t y)
	{
		for (int_t x = x0; x <= x1; ++x)
			for (int_t z = z0; z <= z1; ++z)
			{
				level.setTile(x, y, z, Tile::rock.id);
				for (int_t yy = y + 1; yy < y + 12; ++yy)
					level.setTile(x, yy, z, 0);
			}
	}

	template <typename T>
	int_t countOf(Level &level)
	{
		int_t count = 0;
		for (const auto &entity : level.getAllEntities())
			if (!entity->removed && dynamic_cast<T *>(entity.get()) != nullptr)
				count++;
		return count;
	}

	template <typename T>
	std::shared_ptr<T> firstOf(Level &level)
	{
		for (const auto &entity : level.getAllEntities())
			if (!entity->removed)
				if (auto typed = std::dynamic_pointer_cast<T>(entity))
					return typed;
		return nullptr;
	}
}

int runMobs152Smoke()
{
	Tile::initTiles();
	Items::initItems();
	StatList::init();
	bool ok = true;

	{
		std::unique_ptr<File> workdir(File::open(u"build/mobs152-smoke-workdir"));
		Level::deleteLevel(*workdir, u"mobs152-smoke-world");
	}
	{
		Level level(File::open(u"build/mobs152-smoke-workdir"), u"mobs152-smoke-world", 5LL);
		level.difficulty = 2;
		for (int_t cx = -1; cx <= 4; ++cx)
			for (int_t cz = -1; cz <= 4; ++cz)
				level.getChunk(cx, cz);
		platform(level, -4, -4, 60, 60, 100);

		auto player = std::make_shared<TestPlayer>(level);
		player->name = u"Tester";
		player->moveTo(2.5, 101.0, 2.5, 0.0f, 0.0f);
		level.addEntity(player);

		std::cerr << "mobs152-smoke: ids and eggs" << std::endl;
		ok &= expect(dynamic_cast<Bat *>(EntityIO::newEntity(u"Bat", level).get()) != nullptr, "Bat is registered");
		ok &= expect(dynamic_cast<Witch *>(EntityIO::newEntity(66, level).get()) != nullptr, "Witch is id 66");
		ok &= expect(dynamic_cast<Wither *>(EntityIO::newEntity(u"WitherBoss", level).get()) != nullptr, "WitherBoss is registered");
		ok &= expect(dynamic_cast<WitherSkull *>(EntityIO::newEntity(19, level).get()) != nullptr, "WitherSkull is id 19");
		ok &= expect(EntityIO::getSpawnEgg(65) != nullptr && EntityIO::getSpawnEgg(66) != nullptr, "bat and witch have spawn eggs");

		std::cerr << "mobs152-smoke: bow enchantments" << std::endl;
		{
			ok &= expect(canEnchant(EnchantmentCategory::BOW, *Items::bow), "a bow takes bow enchantments");
			ok &= expect(!canEnchant(EnchantmentCategory::BOW, *Items::swordIron), "a sword does not");
			ok &= expect(Enchantment::arrowDamage.getMaxLevel() == 5 && Enchantment::arrowInfinite.getMaxLevel() == 1, "power goes to V, infinity to I");
		}

		std::cerr << "mobs152-smoke: skeletons" << std::endl;
		{
			auto skeleton = std::make_shared<Skeleton>(level);
			skeleton->moveTo(10.5, 101.0, 2.5, 0.0f, 0.0f);
			level.addEntity(skeleton);
			skeleton->setEntityVariety();
			ItemInstance *held = skeleton->getCarriedItem();
			ok &= expect(held != nullptr && held->itemID == Items::bow->getShiftedIndex(), "an overworld skeleton gets a bow");
			int_t arrowsBefore = countOf<EntityArrow>(level);
			skeleton->performRangedAttack(*player, 1.0f);
			auto arrow = firstOf<EntityArrow>(level);
			ok &= expect(countOf<EntityArrow>(level) == arrowsBefore + 1 && arrow != nullptr && arrow->damage > 1.5, "a skeleton shoots an arrow with 1.5.2 damage");

			Skeleton wither(level);
			wither.setSkeletonType(1);
			ok &= expect(wither.fireImmune && wither.bbHeight > 2.3f && wither.getTexture() == u"/mob/skeleton_wither.png", "a wither skeleton is tall, fireproof and black");
			auto pig = std::make_shared<Pig>(level);
			pig->moveTo(11.5, 101.0, 3.5, 0.0f, 0.0f);
			level.addEntity(pig);
			wither.setEquipment(0, ItemInstance(Items::swordStone->getShiftedIndex(), 1, 0));
			wither.doHurtTarget(*pig);
			ok &= expect(pig->hasEffect(MobEffect::wither), "a wither skeleton withers what it hits");
			int_t before = pig->health;
			for (int_t i = 0; i < 81; ++i)
				pig->tick();
			std::cerr << "DBG pig " << before << " -> " << pig->health << " eff " << pig->hasEffect(MobEffect::wither) << " removed " << pig->removed << std::endl;
			ok &= expect(pig->health < before, "wither takes health over time");
			pig->remove();
		}

		std::cerr << "mobs152-smoke: creeper swells and explodes" << std::endl;
		{
			auto creeper = std::make_shared<Creeper>(level);
			creeper->moveTo(4.5, 101.0, 2.5, 0.0f, 0.0f);
			level.addEntity(creeper);
			creeper->setAttackTarget(player);
			bool swelled = false;
			for (int_t i = 0; i < 120 && !creeper->removed; ++i)
			{
				creeper->tick();
				swelled |= creeper->getSwellDir() > 0;
			}
			ok &= expect(swelled, "the swell goal lights the fuse next to its target");
			ok &= expect(creeper->removed, "the creeper blows up when the fuse runs out");
			platform(level, -4, -4, 20, 20, 100);
			player->moveTo(2.5, 101.0, 2.5, 0.0f, 0.0f);
			player->health = 20;
		}

		std::cerr << "mobs152-smoke: witch" << std::endl;
		{
			Witch witch(level);
			witch.moveTo(30.5, 101.0, 30.5, 0.0f, 0.0f);
			ok &= expect(witch.health == 26, "a witch has 26 health");
			witch.hurtByMagic(nullptr, 6);
			ok &= expect(witch.health == 26, "magic does only 15 percent to a witch");
			witch.invulnerableTime = 0;
			witch.hurt(nullptr, 6);
			ok &= expect(witch.health == 20, "other damage is taken in full");
		}

		std::cerr << "mobs152-smoke: bat" << std::endl;
		{
			for (int_t x = 40; x <= 44; ++x)
				for (int_t z = 40; z <= 44; ++z)
					level.setTile(x, 104, z, Tile::rock.id);
			auto bat = std::make_shared<Bat>(level);
			bat->moveTo(42.5, 103.1, 42.5, 0.0f, 0.0f);
			level.addEntity(bat);
			bat->tick();
			ok &= expect(bat->isResting(), "a bat hangs under a ceiling");
			player->moveTo(42.5, 101.0, 42.5, 0.0f, 0.0f);
			for (int_t i = 0; i < 3; ++i)
				bat->tick();
			ok &= expect(!bat->isResting(), "a player close by wakes it");
			player->moveTo(2.5, 101.0, 2.5, 0.0f, 0.0f);
			bat->remove();
		}

		std::cerr << "mobs152-smoke: wither summoning" << std::endl;
		{
			level.difficulty = 1;
			int_t y = 101;
			level.setTile(21, y, 20, Tile::soulSand.id);
			for (int_t x = 20; x <= 22; ++x)
				level.setTile(x, y + 1, 20, Tile::soulSand.id);
			for (int_t x = 20; x <= 22; ++x)
			{
				ItemInstance skull(Items::skull->getShiftedIndex(), 1, 1);
				Items::skull->useOn(skull, *player, level, x, y + 1, 20, Facing::UP);
			}
			auto wither = firstOf<Wither>(level);
			ok &= expect(wither != nullptr, "three wither skulls on a T of soul sand summon the wither");
			ok &= expect(level.getTile(21, y, 20) == 0 && level.getTile(21, y + 2, 20) == 0, "the soul sand and skulls are used up");
			if (wither != nullptr)
			{
				ok &= expect(wither->getInvulnerableTicks() == 220 && wither->health == 100, "it starts invulnerable at a third of its health");
				ok &= expect(!wither->hurt(player.get(), 10), "it cannot be hurt while it grows");
				for (int_t i = 0; i < 230; ++i)
					wither->tick();
				std::cerr << "DBG wither inv " << wither->getInvulnerableTicks() << " hp " << wither->health << std::endl;
				ok &= expect(wither->getInvulnerableTicks() == 0 && wither->health > 100, "it heals while growing and then wakes");
				CompoundTag tag;
				wither->saveWithoutId(tag);
				ok &= expect(tag.contains(u"Invul"), "the wither saves its invulnerability");
				wither->remove();
			}
		}
	}
	{
		std::unique_ptr<File> workdir(File::open(u"build/mobs152-smoke-workdir"));
		Level::deleteLevel(*workdir, u"mobs152-smoke-world");
	}

	std::cerr << (ok ? "mobs152-smoke: PASS" : "mobs152-smoke: FAIL") << std::endl;
	return ok ? 0 : 1;
}
