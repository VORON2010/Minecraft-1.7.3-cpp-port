#include "world/item/ItemFood.h"

#include "world/entity/player/Player.h"
#include "world/item/ItemInstance.h"
#include "world/level/Level.h"
#include "world/entity/effect/MobEffect.h"

ItemFood::ItemFood(int_t baseId, int_t healAmount, float saturationModifier, bool wolfsFavoriteMeat)
	: Item(baseId), healAmount(healAmount), saturationModifier(saturationModifier), wolfsFavoriteMeat(wolfsFavoriteMeat)
{
	setMaxStackSize(64);
}

ItemFood &ItemFood::setEffect(int_t id, int_t seconds, int_t amplifier, float chance)
{
	effectId = id;
	effectDuration = seconds;
	effectAmplifier = amplifier;
	effectChance = chance;
	return *this;
}

void ItemFood::use(ItemInstance &stack, Level &level, Player &player) const
{
	(void)level;
	if (stack.isEmpty())
		return;
	if (player.canEat(alwaysEdible))
		player.startUsingItem(stack, getUseDuration(stack));
}

void ItemFood::useTimeDepleted(ItemInstance &stack, Level &level, Player &player) const
{
	if (stack.isEmpty())
		return;
	stack.stackSize--;
	player.feed(healAmount, saturationModifier);
	level.playSoundAtEntity(player, u"random.burp", 0.5f, level.random.nextFloat() * 0.1f + 0.9f);
	addEatEffects(stack, level, player);
}

void ItemFood::addEatEffects(ItemInstance &stack, Level &level, Player &player) const
{
	(void)stack;
	if (!level.isOnline && effectId > 0 && level.random.nextFloat() < effectChance)
		player.addEffect(MobEffectInstance(effectId, effectDuration * 20, effectAmplifier));
}

GoldenAppleItem::GoldenAppleItem(int_t baseId, int_t healAmount, float saturationModifier, bool wolfsFavoriteMeat)
	: ItemFood(baseId, healAmount, saturationModifier, wolfsFavoriteMeat)
{
	setHasSubtypes(true);
}

bool GoldenAppleItem::isFoil(const ItemInstance &stack) const
{
	return stack.itemDamage > 0;
}

int_t GoldenAppleItem::getRarity(const ItemInstance &stack) const
{
	return stack.itemDamage == 0 ? 11 : 13;
}

void GoldenAppleItem::addEatEffects(ItemInstance &stack, Level &level, Player &player) const
{
	if (stack.itemDamage > 0)
	{
		if (!level.isOnline)
		{
			player.addEffect(MobEffectInstance(MobEffect::regeneration.id, 600, 3));
			player.addEffect(MobEffectInstance(MobEffect::damageResistance.id, 6000, 0));
			player.addEffect(MobEffectInstance(MobEffect::fireResistance.id, 6000, 0));
		}
	}
	else
		ItemFood::addEatEffects(stack, level, player);
}
