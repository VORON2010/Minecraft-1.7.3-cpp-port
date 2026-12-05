#pragma once

#include "world/level/tile/entity/TileEntity.h"

class Player;

// 1.5.2 EnderChestBlockEntity: only the lid, the items belong to the player
class EnderChestTileEntity : public TileEntity
{
private:
	int_t tickCount = 0;

public:
	float openness = 0.0f;
	float oOpenness = 0.0f;
	int_t openCount = 0;

	jstring getEncodeId() const override { return u"EnderChest"; }
	void tick() override;
	void startOpen();
	void stopOpen();
	bool stillValid(Player &player);
};
