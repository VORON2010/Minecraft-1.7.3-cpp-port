#include "world/item/CarrotOnAStickItem.h"

#include "world/entity/ai/AnimalGoals.h"
#include "world/entity/animal/Pig.h"
#include "world/entity/player/Player.h"
#include "world/item/Items.h"

CarrotOnAStickItem::CarrotOnAStickItem(int_t baseId) : Item(baseId)
{
	setMaxStackSize(1);
	setMaxDamage(25);
}

// 1.5.2 CarrotOnAStickItem.startUsing: a pig with a rider gets a burst of speed for 7 durability
void CarrotOnAStickItem::use(ItemInstance &stack, Level &level, Player &player) const
{
	(void)level;
	Pig *pig = dynamic_cast<Pig *>(player.riding.get());
	if (pig == nullptr || !pig->getControlGoal().canBoost() || getMaxDamage() - stack.itemDamage < 7)
		return;
	pig->getControlGoal().boost();
	stack.damageItem(7, player);
	if (stack.stackSize == 0)
	{
		ItemInstance rod(Items::fishingRod->getShiftedIndex(), 1, 0);
		rod.copyTagFrom(stack);
		stack = rod;
	}
}
