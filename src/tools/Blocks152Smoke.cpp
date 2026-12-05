#include "tools/Blocks152Smoke.h"

#include <array>
#include <iostream>
#include <memory>

#include "java/File.h"
#include "nbt/CompoundTag.h"
#include "nbt/ListTag.h"
#include "util/Memory.h"
#include "world/entity/player/Player.h"
#include "world/inventory/EnderChestInventory.h"
#include "world/item/Item.h"
#include "world/item/ItemInstance.h"
#include "world/item/Items.h"
#include "world/item/crafting/CraftingContainer.h"
#include "world/item/crafting/FurnaceRecipes.h"
#include "world/item/crafting/Recipes.h"
#include "world/level/Level.h"
#include "world/level/tile/AllTiles.h"
#include "world/level/tile/NotGateTile.h"
#include "world/level/tile/CocoaTile.h"
#include "world/level/tile/CropsTile.h"
#include "world/level/tile/EnderChestTile.h"
#include "world/level/tile/FlowerPotTile.h"
#include "world/level/tile/RedstoneLampTile.h"
#include "world/level/tile/SkullTile.h"
#include "world/level/tile/SlabTile.h"
#include "world/level/tile/StairTile.h"
#include "world/level/tile/WallTile.h"
#include "world/level/tile/entity/BeaconTileEntity.h"
#include "world/level/tile/entity/EnderChestTileEntity.h"
#include "world/entity/effect/MobEffect.h"
#include "world/level/tile/BeaconTile.h"
#include "world/level/tile/entity/SkullTileEntity.h"
#include "world/stats/StatList.h"
#include "world/entity/animal/Sheep.h"
#include "world/entity/animal/Pig.h"
#include "world/entity/animal/Cow.h"
#include "world/entity/ai/AnimalGoals.h"
#include "world/entity/item/FireworksRocket.h"
#include "world/entity/item/ItemFrame.h"
#include "world/item/FireworksItems.h"
#include "world/item/ItemFood.h"
#include "world/item/ItemArmor.h"
#include "client/gui/ContainerScreen.h"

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

	struct Grid : public CraftingContainer
	{
		std::array<ItemInstance, 9> slots = {};
		ItemInstance getItem(int_t x, int_t y) const override { return slots[static_cast<std::size_t>(x + y * 3)]; }
	};

	ItemInstance craft(std::initializer_list<std::pair<int_t, ItemInstance>> slots)
	{
		Grid grid;
		for (const auto &slot : slots)
			grid.slots[static_cast<std::size_t>(slot.first)] = slot.second;
		return Recipes::getInstance().getItemFor(grid);
	}

	bool is(const ItemInstance &stack, int_t id, int_t count, int_t damage)
	{
		return !stack.isEmpty() && stack.itemID == id && stack.stackSize == count && stack.itemDamage == damage;
	}

	void platform(Level &level, int_t x0, int_t z0, int_t x1, int_t z1, int_t y)
	{
		for (int_t x = x0; x <= x1; ++x)
			for (int_t z = z0; z <= z1; ++z)
			{
				level.setTile(x, y, z, Tile::rock.id);
				for (int_t yy = y + 1; yy < y + 6; ++yy)
					level.setTile(x, yy, z, 0);
			}
	}
}

int runBlocks152Smoke()
{
	Tile::initTiles();
	Items::initItems();
	StatList::init();
	bool ok = true;

	std::cerr << "blocks152-smoke: ids" << std::endl;
	for (int_t id : {123, 124, 125, 126, 127, 128, 129, 130, 133, 134, 135, 136, 138, 139, 140, 141, 142, 143, 144})
	{
		if (Tile::tiles[id] == nullptr)
			std::cerr << "  missing tile " << id << std::endl;
		ok &= expect(Tile::tiles[id] != nullptr, "every 1.2-1.4.7 block is registered");
	}
	ok &= expect(Items::flowerPot->getShiftedIndex() == 390 && Items::carrot->getShiftedIndex() == 391 && Items::potato->getShiftedIndex() == 392, "flower pot 390, carrot 391, potato 392");
	ok &= expect(Items::goldenCarrot->getShiftedIndex() == 396 && Items::skull->getShiftedIndex() == 397 && Items::carrotOnAStick->getShiftedIndex() == 398, "golden carrot 396, skull 397, carrot on a stick 398");
	ok &= expect(Items::netherStar->getShiftedIndex() == 399 && Items::pumpkinPie->getShiftedIndex() == 400, "nether star 399, pumpkin pie 400");

	std::cerr << "blocks152-smoke: recipes" << std::endl;
	{
		const ItemInstance planks0(Tile::wood.id, 1, 0), planks2(Tile::wood.id, 1, 2);
		const ItemInstance cobble(Tile::cobblestone.id, 1, 0), mossy(Tile::mossyCobblestone.id, 1, 0);
		const ItemInstance redstone(Items::redstone->getShiftedIndex(), 1, 0), glowstone(Tile::glowstone.id, 1, 0);
		const ItemInstance nugget(Items::goldNugget->getShiftedIndex(), 1, 0), carrot(Items::carrot->getShiftedIndex(), 1, 0);
		const ItemInstance obsidian(Tile::obsidian.id, 1, 0), eye(Items::eyeOfEnder->getShiftedIndex(), 1, 0);
		const ItemInstance brick(Items::brick->getShiftedIndex(), 1, 0), emerald(Items::emerald->getShiftedIndex(), 1, 0);

		ok &= expect(is(craft({{1, redstone}, {3, redstone}, {4, glowstone}, {5, redstone}, {7, redstone}}), Tile::redstoneLamp.id, 1, 0), "redstone lamp");
		ok &= expect(is(craft({{0, cobble}, {1, cobble}, {2, cobble}, {3, cobble}, {4, cobble}, {5, cobble}}), Tile::cobbleWall.id, 6, 0), "cobblestone wall");
		ok &= expect(is(craft({{0, mossy}, {1, mossy}, {2, mossy}, {3, mossy}, {4, mossy}, {5, mossy}}), Tile::cobbleWall.id, 6, 1), "mossy cobblestone wall");
		ok &= expect(is(craft({{0, planks2}, {1, planks2}, {2, planks2}}), Tile::woodSlab.id, 6, 2), "birch slabs come from birch planks");
		ok &= expect(is(craft({{0, cobble}, {1, cobble}, {2, cobble}}), Tile::slabSingle.id, 6, 3), "six cobblestone slabs");
		ok &= expect(is(craft({{0, planks2}, {3, planks2}, {4, planks2}, {6, planks2}, {7, planks2}, {8, planks2}}), Tile::stairsBirch.id, 4, 0), "birch stairs");
		ok &= expect(is(craft({{0, planks0}, {3, planks0}, {4, planks0}, {6, planks0}, {7, planks0}, {8, planks0}}), Tile::stairsWood.id, 4, 0), "oak stairs only from oak planks");
		ok &= expect(is(craft({{4, planks0}}), Tile::buttonWood.id, 1, 0), "wooden button");
		ok &= expect(is(craft({{0, brick}, {2, brick}, {4, brick}}), Items::flowerPot->getShiftedIndex(), 1, 0), "flower pot");
		ok &= expect(is(craft({{0, nugget}, {1, nugget}, {2, nugget}, {3, nugget}, {4, carrot}, {5, nugget}, {6, nugget}, {7, nugget}, {8, nugget}}),
			Items::goldenCarrot->getShiftedIndex(), 1, 0), "golden carrot");
		ok &= expect(is(craft({{0, obsidian}, {1, obsidian}, {2, obsidian}, {3, obsidian}, {4, eye}, {5, obsidian}, {6, obsidian}, {7, obsidian}, {8, obsidian}}),
			Tile::enderChest.id, 1, 0), "ender chest");
		ok &= expect(is(craft({{0, ItemInstance(Tile::pumpkin.id, 1, 0)}, {1, ItemInstance(Items::sugar->getShiftedIndex(), 1, 0)}, {2, ItemInstance(Items::egg->getShiftedIndex(), 1, 0)}}),
			Items::pumpkinPie->getShiftedIndex(), 1, 0), "pumpkin pie");
		ok &= expect(is(craft({{0, emerald}, {1, emerald}, {2, emerald}, {3, emerald}, {4, emerald}, {5, emerald}, {6, emerald}, {7, emerald}, {8, emerald}}),
			Tile::emeraldBlock.id, 1, 0), "emerald block");
		ok &= expect(is(craft({{0, ItemInstance(Items::fishingRod->getShiftedIndex(), 1, 0)}, {4, carrot}}), Items::carrotOnAStick->getShiftedIndex(), 1, 0), "carrot on a stick");
		ok &= expect(FurnaceRecipes::getInstance().getResult(ItemInstance(Items::potato->getShiftedIndex(), 1, 0)).itemID == Items::bakedPotato->getShiftedIndex(), "a potato bakes");
		std::cerr << "blocks152-smoke: fireworks" << std::endl;
		{
			const ItemInstance powder(Items::gunpowder->getShiftedIndex(), 1, 0), paper(Items::paper->getShiftedIndex(), 1, 0);
			const ItemInstance redDye(Items::dyePowder->getShiftedIndex(), 1, 1), blueDye(Items::dyePowder->getShiftedIndex(), 1, 4);
			const ItemInstance diamond(Items::diamond->getShiftedIndex(), 1, 0), fireCharge(Items::fireCharge->getShiftedIndex(), 1, 0);
			ItemInstance star = craft({{0, powder}, {1, redDye}, {2, diamond}, {3, fireCharge}});
			ok &= expect(is(star, Items::fireworksCharge->getShiftedIndex(), 1, 0) && star.otherTag != nullptr, "a firework star from powder and dye");
			std::shared_ptr<CompoundTag> explosion = star.otherTag != nullptr ? star.otherTag->getCompound(u"Explosion") : nullptr;
			ok &= expect(explosion != nullptr && explosion->getByte(u"Type") == 1 && explosion->getBoolean(u"Trail")
				&& explosion->getIntArray(u"Colors").size() == 1 && explosion->getIntArray(u"Colors")[0] == 11743532, "the star is a red large ball with a trail");
			ok &= expect(Items::fireworksCharge->getLayerColor(star, 1) == 11743532, "the star tint is its colour");
			ItemInstance faded = craft({{0, star}, {1, blueDye}});
			std::shared_ptr<CompoundTag> fadedExplosion = faded.otherTag != nullptr ? faded.otherTag->getCompound(u"Explosion") : nullptr;
			ok &= expect(fadedExplosion != nullptr && fadedExplosion->getIntArray(u"FadeColors").size() == 1 && explosion->getIntArray(u"FadeColors").empty(),
				"a dye adds a fade colour to a copy of the star");
			ItemInstance rocket = craft({{0, paper}, {1, powder}, {2, powder}, {3, faded}});
			std::shared_ptr<CompoundTag> fireworks = rocket.otherTag != nullptr ? rocket.otherTag->getCompound(u"Fireworks") : nullptr;
			ok &= expect(is(rocket, Items::fireworks->getShiftedIndex(), 1, 0) && fireworks != nullptr && fireworks->getByte(u"Flight") == 2
				&& fireworks->getList(u"Explosions") != nullptr && fireworks->getList(u"Explosions")->size() == 1, "a rocket with flight 2 and one star");
			ok &= expect(craft({{0, paper}, {1, paper}, {2, powder}}).isEmpty(), "two papers make nothing");
			ok &= expect(is(craft({{0, paper}, {1, powder}}), Items::fireworks->getShiftedIndex(), 1, 0), "a plain rocket");
			std::vector<jstring> lines;
			Items::fireworks->appendHoverText(rocket, lines);
			ok &= expect(lines.size() >= 2, "the rocket tooltip shows flight and the star");
		}

		std::cerr << "blocks152-smoke: leather dye and armour" << std::endl;
		{
			const ItemInstance helmet(Items::helmetLeather->getShiftedIndex(), 1, 0);
			const ItemInstance redDye(Items::dyePowder->getShiftedIndex(), 1, 1), yellowDye(Items::dyePowder->getShiftedIndex(), 1, 11);
			ItemInstance red = craft({{0, helmet}, {1, redDye}});
			ok &= expect(red.itemID == helmet.itemID && red.displayColor == 0x993333, "red dye makes a 993333 helmet");
			ItemInstance orange = craft({{0, red}, {1, yellowDye}});
			ok &= expect(orange.displayColor >= 0 && orange.displayColor != red.displayColor, "a second dye mixes the colour");
			ok &= expect(craft({{0, ItemInstance(Items::helmetIron->getShiftedIndex(), 1, 0)}, {1, redDye}}).isEmpty(), "iron can't be dyed");
			CompoundTag tag;
			red.save(tag);
			ItemInstance loaded(tag);
			ok &= expect(loaded.displayColor == 0x993333, "the colour is saved in display.color");
			ok &= expect(Items::helmetLeather->getLayerColor(ItemInstance(Items::helmetLeather->getShiftedIndex(), 1, 0), 0) == 10511680, "plain leather is brown");
			ok &= expect(static_cast<ItemArmor *>(Items::plateDiamond)->damageReduceAmount == 8 && static_cast<ItemArmor *>(Items::helmetLeather)->damageReduceAmount == 1
				&& Items::plateLeather->getMaxDamage() == 80 && Items::bootsDiamond->getMaxDamage() == 429, "armour protection and durability of 1.5.2");
		}

		std::cerr << "blocks152-smoke: frame, apples and tooltips" << std::endl;
		{
			const ItemInstance stick(Items::stick->getShiftedIndex(), 1, 0), leather(Items::leather->getShiftedIndex(), 1, 0);
			ok &= expect(is(craft({{0, stick}, {1, stick}, {2, stick}, {3, stick}, {4, leather}, {5, stick}, {6, stick}, {7, stick}, {8, stick}}),
				Items::itemFrame->getShiftedIndex(), 1, 0), "item frame");
			const ItemInstance nugget(Items::goldNugget->getShiftedIndex(), 1, 0), goldBlock(Tile::goldBlock.id, 1, 0), apple(Items::apple->getShiftedIndex(), 1, 0);
			ok &= expect(is(craft({{0, nugget}, {1, nugget}, {2, nugget}, {3, nugget}, {4, apple}, {5, nugget}, {6, nugget}, {7, nugget}, {8, nugget}}),
				Items::appleGold->getShiftedIndex(), 1, 0), "golden apple from nuggets");
			ok &= expect(is(craft({{0, goldBlock}, {1, goldBlock}, {2, goldBlock}, {3, goldBlock}, {4, apple}, {5, goldBlock}, {6, goldBlock}, {7, goldBlock}, {8, goldBlock}}),
				Items::appleGold->getShiftedIndex(), 1, 1), "enchanted golden apple from blocks");
			ItemInstance enchantedApple(Items::appleGold->getShiftedIndex(), 1, 1);
			ok &= expect(enchantedApple.isFoil() && Items::appleGold->getRarity(enchantedApple) == 13, "the enchanted apple shines and is epic");
			std::vector<jstring> tip = ContainerScreen::getTooltipLines(enchantedApple, nullptr);
			ok &= expect(!tip.empty() && tip[0].size() > 2 && tip[0][1] == u'd', "an epic name is light purple");
			ItemInstance disc(Items::recordCat->getShiftedIndex(), 1, 0);
			tip = ContainerScreen::getTooltipLines(disc, nullptr);
			ok &= expect(tip.size() == 2 && tip[0][1] == u'b' && tip[1] == jstring(u"\u00a77C418 - cat"), "a disc is rare and names its author");
		}
	}

	{
		std::unique_ptr<File> workdir(File::open(u"build/blocks152-smoke-workdir"));
		Level::deleteLevel(*workdir, u"blocks152-smoke-world");
	}
	{
		Level level(File::open(u"build/blocks152-smoke-workdir"), u"blocks152-smoke-world", 152LL);
		level.difficulty = 2;
		for (int_t cx = -1; cx <= 2; ++cx)
			for (int_t cz = -1; cz <= 2; ++cz)
				level.getChunk(cx, cz);
		const int_t y = 100;
		platform(level, -4, -4, 30, 30, y);

		auto player = std::make_shared<TestPlayer>(level);
		player->name = u"Tester";
		player->moveTo(0.5, y + 1.0, 0.5, 0.0f, 0.0f);
		level.addEntity(player);

		std::cerr << "blocks152-smoke: redstone lamp" << std::endl;
		{
			level.setTile(2, y + 1, 2, Tile::redstoneLamp.id);
			ok &= expect(level.getTile(2, y + 1, 2) == Tile::redstoneLamp.id, "an unpowered lamp stays off");
			level.setTileAndData(3, y + 1, 2, Tile::torchRedstoneActive.id, 5);
			ok &= expect(level.getTile(2, y + 1, 2) == Tile::redstoneLampLit.id, "a redstone torch lights the lamp");
		}

		std::cerr << "blocks152-smoke: crops" << std::endl;
		{
			level.setTile(5, y, 5, Tile::farmland.id);
			ok &= expect(ItemInstance(Items::carrot->getShiftedIndex(), 1, 0).useOn(*player, level, 5, y, 5, Facing::UP), "a carrot plants on farmland");
			ok &= expect(level.getTile(5, y + 1, 5) == Tile::carrots.id, "the carrot becomes a carrot crop");
			ItemInstance boneMeal(Items::dyePowder->getShiftedIndex(), 5, 15);
			boneMeal.useOn(*player, level, 5, y + 1, 5, Facing::UP);
			int_t grown = level.getData(5, y + 1, 5);
			ok &= expect(grown >= 2 && grown <= 5, "bone meal grows carrots 2 to 5 stages, as in 1.5");
			for (int_t i = 0; i < 4 && level.getData(5, y + 1, 5) < 7; ++i)
				boneMeal.useOn(*player, level, 5, y + 1, 5, Facing::UP);
			ok &= expect(level.getData(5, y + 1, 5) == 7, "a few more uses ripen them");
		}

		std::cerr << "blocks152-smoke: cocoa" << std::endl;
		{
			level.setTileAndData(8, y + 1, 8, Tile::treeTrunk.id, 3);
			level.setTileAndData(8, y + 1, 9, Tile::cocoa.id, 2);
			ok &= expect(Tile::cocoa.canSurvive(level, 8, y + 1, 9), "cocoa holds on to a jungle log");
			level.setTileAndData(8, y + 1, 8, Tile::treeTrunk.id, 0);
			ok &= expect(!Tile::cocoa.canSurvive(level, 8, y + 1, 9), "cocoa falls off an oak log");
			level.setTile(8, y + 1, 9, 0);
			level.setTile(8, y + 1, 8, 0);
		}

		std::cerr << "blocks152-smoke: walls and pots" << std::endl;
		{
			level.setTile(11, y + 1, 11, Tile::cobbleWall.id);
			level.setTile(12, y + 1, 11, Tile::cobbleWall.id);
			ok &= expect(Tile::cobbleWall.connectsTo(level, 12, y + 1, 11), "a wall connects to a wall");
			ok &= expect(!Tile::cobbleWall.connectsTo(level, 11, y + 1, 12), "a wall does not connect to air");
			ok &= expect(Tile::cobbleWall.getDescriptionIdForData(1) == u"tile.cobbleWall.mossy", "the mossy wall has its own name");

			level.setTile(14, y + 1, 14, Tile::flowerPot.id);
			player->inventory.setInventorySlotContents(player->inventory.currentItem, ItemInstance(Tile::rose.id, 1, 0));
			Tile::flowerPot.use(level, 14, y + 1, 14, *player);
			ok &= expect(level.getData(14, y + 1, 14) == 1, "a rose goes into the pot");
			ok &= expect(FlowerPotTile::getPlant(1).itemID == Tile::rose.id, "the pot knows it holds a rose");
		}

		std::cerr << "blocks152-smoke: ender chest" << std::endl;
		{
			level.setTile(17, y + 1, 17, Tile::enderChest.id);
			auto chest = std::dynamic_pointer_cast<EnderChestTileEntity>(level.getTileEntity(17, y + 1, 17));
			ok &= expect(chest != nullptr, "the ender chest has its tile entity");
			player->enderChestInventory->setInventorySlotContents(5, ItemInstance(Items::diamond->getShiftedIndex(), 3, 0));
			CompoundTag tag;
			player->addAdditionalSaveData(tag);
			auto other = std::make_shared<TestPlayer>(level);
			other->readAdditionalSaveData(tag);
			const ItemInstance *kept = other->enderChestInventory->getStackInSlot(5);
			ok &= expect(kept != nullptr && kept->itemID == Items::diamond->getShiftedIndex() && kept->stackSize == 3, "ender items are saved with the player");
			if (chest != nullptr)
			{
				player->enderChestInventory->setActiveChest(chest.get());
				player->enderChestInventory->startOpen();
				ok &= expect(chest->openCount == 1, "opening counts a viewer");
				player->enderChestInventory->stopOpen();
				ok &= expect(chest->openCount == 0, "closing lets the lid go");
			}
			ok &= expect(Tile::enderChest.getResource(0, level.random) == Tile::obsidian.id && Tile::enderChest.getResourceCount(level.random) == 8, "a broken ender chest gives eight obsidian");
		}

		std::cerr << "blocks152-smoke: skulls" << std::endl;
		{
			ItemInstance head(Items::skull->getShiftedIndex(), 1, 4);
			ok &= expect(head.useOn(*player, level, 20, y, 20, Facing::UP), "a creeper head goes on the floor");
			auto skull = std::dynamic_pointer_cast<SkullTileEntity>(level.getTileEntity(20, y + 1, 20));
			ok &= expect(level.getTile(20, y + 1, 20) == Tile::skull.id && level.getData(20, y + 1, 20) == 1, "the skull block stands on its base");
			ok &= expect(skull != nullptr && skull->getSkullType() == 4, "the skull remembers its type");
			if (skull != nullptr)
			{
				skull->setRotation(5);
				CompoundTag tag;
				skull->save(tag);
				SkullTileEntity loaded;
				loaded.load(tag);
				ok &= expect(loaded.getSkullType() == 4 && loaded.getRotation() == 5, "skull type and rotation survive saving");
			}
			ok &= expect(Items::skull->getDescriptionId(head) == u"item.skull.creeper", "the creeper head has its own name");

			// wither pattern: the boss is not in the game yet, so the blocks must stay
			level.setTile(24, y + 1, 25, Tile::soulSand.id);
			level.setTile(24, y + 2, 24, Tile::soulSand.id);
			level.setTile(24, y + 2, 25, Tile::soulSand.id);
			level.setTile(24, y + 2, 26, Tile::soulSand.id);
			for (int_t z = 24; z <= 26; ++z)
			{
				ItemInstance wither(Items::skull->getShiftedIndex(), 1, 1);
				wither.useOn(*player, level, 24, y + 2, z, Facing::UP);
			}
			ok &= expect(level.getTile(24, y + 3, 24) == Tile::skull.id && level.getTile(24, y + 2, 25) == Tile::soulSand.id, "no Wither yet: the pattern stays untouched");
		}

		std::cerr << "blocks152-smoke: beacon" << std::endl;
		{
			// a one-step iron pyramid under open sky
			const int_t bx = 4, bz = 24;
			for (int_t xx = bx - 1; xx <= bx + 1; ++xx)
				for (int_t zz = bz - 1; zz <= bz + 1; ++zz)
					level.setTile(xx, y + 1, zz, Tile::ironBlock.id);
			level.setTile(bx, y + 2, bz, Tile::beacon.id);
			auto beacon = std::dynamic_pointer_cast<BeaconTileEntity>(level.getTileEntity(bx, y + 2, bz));
			ok &= expect(beacon != nullptr, "the beacon has its tile entity");
			if (beacon != nullptr)
			{
				player->moveTo(bx + 0.5, y + 3.0, bz + 2.5, 0.0f, 0.0f);
				level.time = 160;
				beacon->tick();
				ok &= expect(beacon->getLevels() == 1, "one full step makes a level 1 beacon");
				beacon->setPrimaryEffect(MobEffect::damageBoost.id);
				ok &= expect(beacon->getPrimaryEffect() == 0, "strength needs three steps");
				beacon->setPrimaryEffect(MobEffect::movementSpeed.id);
				ok &= expect(beacon->getPrimaryEffect() == MobEffect::movementSpeed.id, "speed is open at level 1");
				level.time = 240;
				beacon->tick();
				ok &= expect(player->hasEffect(MobEffect::movementSpeed), "the beacon gives speed to a player nearby");
				CompoundTag tag;
				beacon->save(tag);
				BeaconTileEntity loaded;
				loaded.load(tag);
				ok &= expect(loaded.getLevels() == 1 && loaded.getPrimaryEffect() == MobEffect::movementSpeed.id, "beacon powers survive saving");
				ok &= expect(BeaconTileEntity::isPayment(ItemInstance(Items::emerald->getShiftedIndex(), 1, 0))
					&& !BeaconTileEntity::isPayment(ItemInstance(Items::coal->getShiftedIndex(), 1, 0)), "only ingots, diamonds and emeralds pay");
			}
		}

		std::cerr << "blocks152-smoke: animals on goals" << std::endl;
		{
			auto cowA = std::make_shared<Cow>(level);
			auto cowB = std::make_shared<Cow>(level);
			cowA->moveTo(26.5, y + 1.0, 26.5, 0.0f, 0.0f);
			cowB->moveTo(27.5, y + 1.0, 26.5, 0.0f, 0.0f);
			level.addEntity(cowA);
			level.addEntity(cowB);
			ok &= expect(cowA->useNewAi() && cowA->getMaxHealth() == 10, "cows run on goals");
			cowA->setInLove();
			cowB->setInLove();
			BreedGoal breed(*cowA, 0.2f);
			ok &= expect(breed.canUse(), "a cow in love finds its partner");
			for (int_t i = 0; i < 60 && breed.canContinueToUse(); ++i)
				breed.tick();
			std::shared_ptr<Cow> calf;
			for (const auto &entity : level.entities)
				if (auto cow = std::dynamic_pointer_cast<Cow>(entity))
					if (cow->getAge() < 0)
						calf = cow;
			ok &= expect(calf != nullptr && calf->getAge() == -24000, "two cows in love make a calf");
			ok &= expect(cowA->getAge() == 6000 && !cowA->isInLove() && !cowB->isInLove(), "the parents rest for 6000 ticks");
			FollowParentGoal follow(*calf, 0.25f);
			calf->moveTo(20.5, y + 1.0, 26.5, 0.0f, 0.0f);
			ok &= expect(follow.canUse(), "a calf away from the herd follows a parent");

			auto red = std::make_shared<Sheep>(level);
			auto yellow = std::make_shared<Sheep>(level);
			red->setFleeceColor(14);
			yellow->setFleeceColor(4);
			auto lamb = std::dynamic_pointer_cast<Sheep>(red->getBreedOffspring(*yellow));
			ok &= expect(lamb != nullptr && lamb->getFleeceColor() == 1, "red and yellow sheep have an orange lamb");
			red->setSheared(true);
			red->ate();
			ok &= expect(!red->isSheared(), "eating grass grows the wool back");
			lamb->setAge(-2000);
			lamb->ate();
			ok &= expect(lamb->getAge() == -800, "eating grass makes a lamb grow faster");
			red->handleEntityEvent(10);
			ok &= expect(std::fabs(red->getHeadEatAngleScale(0.0f) - Mth::PI / 5.0f) < 0.001f, "the sheep lowers its head to eat");

			auto pig = std::make_shared<Pig>(level);
			pig->moveTo(24.5, y + 1.0, 28.5, 0.0f, 0.0f);
			level.addEntity(pig);
			pig->setSaddled(true);
			player->ride(pig);
			ok &= expect(pig->rider.get() == player.get(), "the player sits on the saddled pig");
			player->inventory.setItem(player->inventory.currentItem, ItemInstance(Items::stick->getShiftedIndex(), 1, 0));
			ok &= expect(!pig->getControlGoal().canUse(), "without the rod the pig walks on its own");
			player->inventory.setItem(player->inventory.currentItem, ItemInstance(Items::carrotOnAStick->getShiftedIndex(), 1, 0));
			ok &= expect(pig->getControlGoal().canUse(), "a carrot on a stick steers the pig");
			ItemInstance *rod = player->inventory.getSelected();
			Items::carrotOnAStick->use(*rod, level, *player);
			ok &= expect(!pig->getControlGoal().isBoosting() && rod->itemDamage == 0, "no boost before the pig gets going");
			pig->getControlGoal().start();
			player->abilities.instabuild = true;
			for (int_t i = 0; i < 80; ++i)
				pig->getControlGoal().tick();
			player->abilities.instabuild = false;
			Items::carrotOnAStick->use(*rod, level, *player);
			ok &= expect(pig->getControlGoal().isBoosting() && rod->itemDamage == 7, "the boost costs 7 durability");
			player->ride(nullptr);
			player->moveTo(0.5, y + 1.0, 0.5, 0.0f, 0.0f);
			pig->remove();
			cowA->remove();
			cowB->remove();
			calf->remove();
		}

		std::cerr << "blocks152-smoke: item frame and rocket" << std::endl;
		{
			platform(level, 20, 20, 24, 24, y);
			level.setTile(22, y + 1, 22, Tile::rock.id);
			ItemInstance frameItem(Items::itemFrame->getShiftedIndex(), 2, 0);
			ok &= expect(frameItem.useOn(*player, level, 22, y + 1, 22, Facing::SOUTH) && frameItem.stackSize == 1, "a frame hangs on the south side");
			std::shared_ptr<ItemFrame> frame;
			for (const auto &entity : level.entities)
				if (auto found = std::dynamic_pointer_cast<ItemFrame>(entity))
					frame = found;
			ok &= expect(frame != nullptr && frame->dir == 0 && frame->blockZ == 22, "the frame faces south");
			ItemInstance diamonds(Items::diamond->getShiftedIndex(), 5, 0);
			player->inventory.setItem(player->inventory.currentItem, diamonds);
			if (frame != nullptr)
			{
				frame->interact(*player);
				ok &= expect(frame->getItem().itemID == Items::diamond->getShiftedIndex() && frame->getItem().stackSize == 1, "the frame takes one diamond");
				ok &= expect(player->inventory.getSelected() != nullptr && player->inventory.getSelected()->stackSize == 4, "the player keeps the other four");
				frame->interact(*player);
				ok &= expect(frame->getRotation() == 1, "using it again turns the item");
				CompoundTag saved;
				frame->saveWithoutId(saved);
				ItemFrame loaded(level);
				loaded.load(saved);
				ok &= expect(loaded.getItem().itemID == Items::diamond->getShiftedIndex() && loaded.getRotation() == 1 && loaded.dir == 0, "frame NBT round trip");
				level.setTile(22, y + 1, 22, 0);
				ok &= expect(!frame->canSurvive(), "without the wall the frame falls");
			}

			ItemInstance star(Items::fireworksCharge->getShiftedIndex(), 1, 0);
			ItemInstance rocketItem(Items::fireworks->getShiftedIndex(), 1, 0);
			{
				auto root = std::make_shared<CompoundTag>();
				auto fw = Util::make_unique<CompoundTag>();
				fw->putByte(u"Flight", 1);
				root->putCompound(u"Fireworks", std::move(fw));
				rocketItem.otherTag = root;
			}
			FireworksRocket rocket(level, 21.5, y + 1.0, 21.5, rocketItem);
			ok &= expect(rocket.getLifetime() >= 20 && rocket.getLifetime() <= 31, "flight 1 lives 20 to 31 ticks");
			CompoundTag rocketTag;
			rocket.saveWithoutId(rocketTag);
			FireworksRocket rocketLoaded(level);
			rocketLoaded.load(rocketTag);
			ok &= expect(rocketLoaded.getLifetime() == rocket.getLifetime() && rocketLoaded.getItem().otherTag != nullptr, "rocket NBT round trip");
		}

		std::cerr << "blocks152-smoke: slabs, stairs and logs" << std::endl;
		{
			ItemInstance slabs(Tile::woodSlab.id, 4, 1);
			ok &= expect(slabs.useOn(*player, level, 26, y, 2, Facing::UP), "a spruce slab goes down");
			ok &= expect(level.getTile(26, y + 1, 2) == Tile::woodSlab.id && level.getData(26, y + 1, 2) == 1, "the slab keeps its wood");
			slabs.useOn(*player, level, 26, y + 1, 2, Facing::UP);
			ok &= expect(level.getTile(26, y + 1, 2) == Tile::woodSlabDouble.id, "two slabs make a double slab");
			ok &= expect(Tile::stairsWood.hasSolidTop(4) && !Tile::stairsWood.hasSolidTop(0), "upside-down stairs have a solid top");
			int_t barkUp = Tile::treeTrunk.getTexture(Facing::UP, 0);
			int_t barkSide = Tile::treeTrunk.getTexture(Facing::UP, 4);
			ok &= expect(barkUp != barkSide, "a log lying on its side shows bark on top");
		}
	}
	{
		std::unique_ptr<File> workdir(File::open(u"build/blocks152-smoke-workdir"));
		Level::deleteLevel(*workdir, u"blocks152-smoke-world");
	}

	std::cerr << (ok ? "blocks152-smoke: PASS" : "blocks152-smoke: FAIL") << std::endl;
	return ok ? 0 : 1;
}
