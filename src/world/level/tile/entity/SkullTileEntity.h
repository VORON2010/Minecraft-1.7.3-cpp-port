#pragma once

#include "world/level/tile/entity/TileEntity.h"

// 1.5.2 SkullBlockEntity: 0 skeleton, 1 wither skeleton, 2 zombie, 3 player, 4 creeper
class SkullTileEntity : public TileEntity
{
private:
	int_t skullType = 0;
	int_t rotation = 0;
	jstring extraType;

public:
	jstring getEncodeId() const override { return u"Skull"; }
	void load(CompoundTag &tag) override;
	void save(CompoundTag &tag) override;

	void setSkullType(int_t type, const jstring &extra) { skullType = type; extraType = extra; }
	int_t getSkullType() const { return skullType; }
	int_t getRotation() const { return rotation; }
	void setRotation(int_t value) { rotation = value; }
	const jstring &getExtraType() const { return extraType; }
};
