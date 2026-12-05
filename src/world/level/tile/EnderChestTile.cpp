#include "world/level/tile/EnderChestTile.h"

#include "client/player/LocalPlayer.h"
#include "util/Memory.h"
#include "util/Mth.h"
#include "world/entity/player/Player.h"
#include "world/inventory/EnderChestInventory.h"
#include "world/level/Level.h"
#include "world/level/tile/entity/EnderChestTileEntity.h"

EnderChestTile::EnderChestTile(int_t id) : Tile(id, 37, Material::stone)
{
	Tile::isEntityTile[id] = true;
	updateDefaultShape();
	updateCachedProperties();
}

void EnderChestTile::updateDefaultShape()
{
	setShape(0.0625f, 0.0f, 0.0625f, 0.9375f, 0.875f, 0.9375f);
}

int_t EnderChestTile::getResource(int_t data, Random &random)
{
	(void)data;
	(void)random;
	return Tile::obsidian.id;
}

int_t EnderChestTile::getResourceCount(Random &random)
{
	(void)random;
	return 8;
}

void EnderChestTile::setPlacedBy(Level &level, int_t x, int_t y, int_t z, Player &player)
{
	int_t facing = 0;
	int_t rotation = Mth::floor(static_cast<double>(player.yRot * 4.0f / 360.0f) + 0.5) & 3;
	if (rotation == 0)
		facing = 2;
	if (rotation == 1)
		facing = 5;
	if (rotation == 2)
		facing = 3;
	if (rotation == 3)
		facing = 4;
	level.setData(x, y, z, facing);
}

bool EnderChestTile::use(Level &level, int_t x, int_t y, int_t z, Player &player)
{
	auto chest = std::dynamic_pointer_cast<EnderChestTileEntity>(level.getTileEntity(x, y, z));
	if (player.enderChestInventory == nullptr || chest == nullptr)
		return true;
	if (level.isSolidTile(x, y + 1, z) || level.isOnline)
		return true;
	player.enderChestInventory->setActiveChest(chest.get());
	if (auto *local = dynamic_cast<LocalPlayer *>(&player))
		local->startChest(std::static_pointer_cast<IInventory>(player.enderChestInventory));
	return true;
}

void EnderChestTile::onPlace(Level &level, int_t x, int_t y, int_t z)
{
	level.setTileEntity(x, y, z, Util::make_shared<EnderChestTileEntity>());
}

void EnderChestTile::onRemove(Level &level, int_t x, int_t y, int_t z)
{
	level.removeTileEntity(x, y, z);
}

void EnderChestTile::animateTick(Level &level, int_t x, int_t y, int_t z, Random &random)
{
	for (int_t i = 0; i < 3; ++i)
	{
		double py = y + random.nextFloat();
		double ya = (random.nextFloat() - 0.5) * 0.125;
		int_t sx = random.nextInt(2) * 2 - 1;
		int_t sz = random.nextInt(2) * 2 - 1;
		double pz = z + 0.5 + 0.25 * sz;
		double za = random.nextFloat() * 1.0f * sz;
		double px = x + 0.5 + 0.25 * sx;
		double xa = random.nextFloat() * 1.0f * sx;
		level.addParticle(u"portal", px, py, pz, xa, ya, za);
	}
}
