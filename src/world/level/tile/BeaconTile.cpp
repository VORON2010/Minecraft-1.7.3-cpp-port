#include "world/level/tile/BeaconTile.h"

#include "client/player/LocalPlayer.h"
#include "util/Memory.h"
#include "world/entity/player/Player.h"
#include "world/item/ItemInstance.h"
#include "world/level/Level.h"
#include "world/level/tile/entity/BeaconTileEntity.h"

BeaconTile::BeaconTile(int_t id) : Tile(id, 41, Material::glass)
{
	Tile::isEntityTile[id] = true;
	updateCachedProperties();
}

bool BeaconTile::use(Level &level, int_t x, int_t y, int_t z, Player &player)
{
	if (level.isOnline)
		return true;
	auto beacon = std::dynamic_pointer_cast<BeaconTileEntity>(level.getTileEntity(x, y, z));
	if (beacon != nullptr)
		if (auto *local = dynamic_cast<LocalPlayer *>(&player))
			local->startBeacon(beacon);
	return true;
}

void BeaconTile::onPlace(Level &level, int_t x, int_t y, int_t z)
{
	level.setTileEntity(x, y, z, Util::make_shared<BeaconTileEntity>());
}

void BeaconTile::onRemove(Level &level, int_t x, int_t y, int_t z)
{
	level.removeTileEntity(x, y, z);
}

void BeaconTile::setPlacedBy(Level &level, int_t x, int_t y, int_t z, Player &player)
{
	const ItemInstance *held = player.inventory.getSelected();
	if (held == nullptr || held->customName.empty())
		return;
	if (auto beacon = std::dynamic_pointer_cast<BeaconTileEntity>(level.getTileEntity(x, y, z)))
		beacon->setCustomName(held->customName);
}
