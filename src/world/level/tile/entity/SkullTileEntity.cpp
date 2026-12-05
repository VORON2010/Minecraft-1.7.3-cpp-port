#include "world/level/tile/entity/SkullTileEntity.h"

#include "nbt/CompoundTag.h"

void SkullTileEntity::save(CompoundTag &tag)
{
	TileEntity::save(tag);
	tag.putByte(u"SkullType", static_cast<byte_t>(skullType & 0xFF));
	tag.putByte(u"Rot", static_cast<byte_t>(rotation & 0xFF));
	tag.putString(u"ExtraType", extraType);
}

void SkullTileEntity::load(CompoundTag &tag)
{
	TileEntity::load(tag);
	skullType = tag.getByte(u"SkullType");
	rotation = tag.getByte(u"Rot");
	if (tag.contains(u"ExtraType"))
		extraType = tag.getString(u"ExtraType");
}
