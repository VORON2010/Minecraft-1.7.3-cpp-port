#pragma once

#include "Facing.h"
#include "java/Type.h"

class ItemInstance;
class Player;
class Level;

// 1.5.2 BlockItem.useOn: put the tile of a stack next to the clicked face
namespace TilePlacement
{
	// where the hit landed inside the clicked block, set by the game mode before using an item
	extern float clickX, clickY, clickZ;

	bool place(ItemInstance &stack, Player &player, Level &level, int_t x, int_t y, int_t z, Facing face, int_t tileId, int_t data);
	void offset(int_t &x, int_t &y, int_t &z, Facing face);
}
