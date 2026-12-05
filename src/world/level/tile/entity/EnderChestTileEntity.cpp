#include "world/level/tile/entity/EnderChestTileEntity.h"

#include "world/entity/player/Player.h"
#include "world/level/Level.h"

void EnderChestTileEntity::tick()
{
	TileEntity::tick();
	++tickCount;
	oOpenness = openness;
	const float speed = 0.1f;
	if (openCount > 0 && openness == 0.0f)
		level->playSoundEffect(x + 0.5, y + 0.5, z + 0.5, u"random.chestopen", 0.5f, level->random.nextFloat() * 0.1f + 0.9f);
	if ((openCount == 0 && openness > 0.0f) || (openCount > 0 && openness < 1.0f))
	{
		float before = openness;
		openness += openCount > 0 ? speed : -speed;
		if (openness > 1.0f)
			openness = 1.0f;
		if (openness < 0.5f && before >= 0.5f)
			level->playSoundEffect(x + 0.5, y + 0.5, z + 0.5, u"random.chestclosed", 0.5f, level->random.nextFloat() * 0.1f + 0.9f);
		if (openness < 0.0f)
			openness = 0.0f;
	}
}

void EnderChestTileEntity::startOpen()
{
	++openCount;
}

void EnderChestTileEntity::stopOpen()
{
	--openCount;
}

bool EnderChestTileEntity::stillValid(Player &player)
{
	if (level == nullptr || level->getTileEntity(x, y, z).get() != this)
		return false;
	return player.distanceToSqr(x + 0.5, y + 0.5, z + 0.5) <= 64.0;
}
