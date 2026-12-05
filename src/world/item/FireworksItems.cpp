#include "world/item/FireworksItems.h"

#include <memory>

#include "nbt/CompoundTag.h"
#include "nbt/ListTag.h"
#include "world/entity/item/FireworksRocket.h"
#include "world/entity/player/Player.h"
#include "world/item/ItemInstance.h"
#include "world/level/Level.h"
#include "world/stats/StatCollector.h"

namespace
{
	jstring trimmed(const jstring &text)
	{
		size_t start = 0;
		while (start < text.size() && text[start] <= u' ')
			++start;
		size_t end = text.size();
		while (end > start && text[end - 1] <= u' ')
			--end;
		return text.substr(start, end - start);
	}

	std::shared_ptr<CompoundTag> subTag(const ItemInstance &stack, const char16_t *name)
	{
		if (stack.otherTag == nullptr || !stack.otherTag->contains(name))
			return nullptr;
		return stack.otherTag->getCompound(name);
	}

	jstring colorList(const std::vector<int_t> &colors)
	{
		jstring text;
		bool first = true;
		for (int_t color : colors)
		{
			if (!first)
				text += u", ";
			first = false;
			bool known = false;
			for (int_t i = 0; i < 16; ++i)
				if (color == FireworksChargeItem::DYE_COLORS[i])
				{
					known = true;
					text += StatCollector::translate(jstring(u"item.fireworksCharge.") + FireworksChargeItem::DYE_KEYS[i]);
					break;
				}
			if (!known)
				text += StatCollector::translate(u"item.fireworksCharge.customColor");
		}
		return text;
	}
}

const int_t FireworksChargeItem::DYE_COLORS[16] = {
	1973019, 11743532, 3887386, 5320730, 2437522, 8073150, 2651799, 11250603, 4408131, 14188952, 4312372, 14602026, 6719955, 12801229, 15435844, 15790320};

const char16_t *const FireworksChargeItem::DYE_KEYS[16] = {
	u"black", u"red", u"green", u"brown", u"blue", u"purple", u"cyan", u"silver", u"gray", u"pink", u"lime", u"yellow", u"lightBlue", u"magenta", u"orange", u"white"};

bool FireworksItem::useOnHit(ItemInstance &stack, Player &player, Level &level, int_t x, int_t y, int_t z, Facing face, float clickX, float clickY, float clickZ) const
{
	(void)face;
	if (level.isOnline)
		return false;
	level.addEntity(std::make_shared<FireworksRocket>(level, x + clickX, y + clickY, z + clickZ, stack));
	if (!player.abilities.instabuild)
		--stack.stackSize;
	return true;
}

void FireworksItem::appendHoverText(const ItemInstance &stack, std::vector<jstring> &lines) const
{
	auto fireworks = subTag(stack, u"Fireworks");
	if (fireworks == nullptr)
		return;
	if (fireworks->contains(u"Flight"))
		lines.push_back(StatCollector::translate(u"item.fireworks.flight") + u" " + String::toString(static_cast<int_t>(fireworks->getByte(u"Flight"))));
	auto explosions = fireworks->getList(u"Explosions");
	if (explosions == nullptr)
		return;
	for (int_t i = 0; i < explosions->size(); ++i)
	{
		auto explosion = std::dynamic_pointer_cast<CompoundTag>(explosions->get(i));
		if (explosion == nullptr)
			continue;
		std::vector<jstring> info;
		FireworksChargeItem::addExplosionInfo(*explosion, info);
		for (size_t j = 1; j < info.size(); ++j)
			info[j] = u"  " + info[j];
		lines.insert(lines.end(), info.begin(), info.end());
	}
}

int_t FireworksChargeItem::getLayerIcon(const ItemInstance &stack, int_t layer) const
{
	return layer == 1 ? getIcon(stack) + 1 : getIcon(stack);
}

int_t FireworksChargeItem::getLayerColor(const ItemInstance &stack, int_t layer) const
{
	if (layer != 1)
		return Item::getLayerColor(stack, layer);
	auto explosion = subTag(stack, u"Explosion");
	if (explosion == nullptr || !explosion->contains(u"Colors"))
		return 9079434;
	const std::vector<int_t> &colors = explosion->getIntArray(u"Colors");
	if (colors.empty())
		return 9079434;
	if (colors.size() == 1)
		return colors[0];
	int_t r = 0, g = 0, b = 0;
	for (int_t color : colors)
	{
		r += (color & 0xFF0000) >> 16;
		g += (color & 0xFF00) >> 8;
		b += color & 0xFF;
	}
	int_t count = static_cast<int_t>(colors.size());
	return (r / count) << 16 | (g / count) << 8 | (b / count);
}

void FireworksChargeItem::appendHoverText(const ItemInstance &stack, std::vector<jstring> &lines) const
{
	auto explosion = subTag(stack, u"Explosion");
	if (explosion != nullptr)
		addExplosionInfo(*explosion, lines);
}

void FireworksChargeItem::addExplosionInfo(const CompoundTag &explosion, std::vector<jstring> &lines)
{
	byte_t type = explosion.getByte(u"Type");
	if (type >= 0 && type <= 4)
		lines.push_back(trimmed(StatCollector::translate(u"item.fireworksCharge.type." + String::toString(static_cast<int_t>(type)))));
	else
		lines.push_back(trimmed(StatCollector::translate(u"item.fireworksCharge.type")));
	const std::vector<int_t> &colors = explosion.getIntArray(u"Colors");
	if (!colors.empty())
		lines.push_back(colorList(colors));
	const std::vector<int_t> &fades = explosion.getIntArray(u"FadeColors");
	if (!fades.empty())
		lines.push_back(StatCollector::translate(u"item.fireworksCharge.fadeTo") + u" " + colorList(fades));
	if (explosion.getBoolean(u"Trail"))
		lines.push_back(StatCollector::translate(u"item.fireworksCharge.trail"));
	if (explosion.getBoolean(u"Flicker"))
		lines.push_back(StatCollector::translate(u"item.fireworksCharge.flicker"));
}
