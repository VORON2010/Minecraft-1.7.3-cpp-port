#include "world/item/WrittenBookItem.h"

#include "nbt/CompoundTag.h"
#include "world/item/ItemInstance.h"
#include "client/player/LocalPlayer.h"
#include "world/stats/StatCollector.h"

jstring WrittenBookItem::getHoverName(const ItemInstance &stack) const
{
	if (stack.otherTag != nullptr && stack.otherTag->contains(u"title"))
		return stack.otherTag->getString(u"title");
	return u"";
}

void WrittenBookItem::appendHoverText(const ItemInstance &stack, std::vector<jstring> &lines) const
{
	if (stack.otherTag != nullptr && stack.otherTag->contains(u"author"))
		lines.push_back(u"\u00a77" + StatCollector::translate(u"book.byAuthor", stack.otherTag->getString(u"author")));
}

// 1.5.2 startUsing -> PlayerEntity.openEditBookScreen
void WritableBookItem::use(ItemInstance &stack, Level &level, Player &player) const
{
	(void)level;
	if (auto *local = dynamic_cast<LocalPlayer *>(&player))
		local->openEditBookScreen(stack);
}

void WrittenBookItem::use(ItemInstance &stack, Level &level, Player &player) const
{
	(void)level;
	if (auto *local = dynamic_cast<LocalPlayer *>(&player))
		local->openEditBookScreen(stack);
}
