#pragma once

#include <vector>

#include "nbt/Tag.h"

// 1.5.2 NbtIntArray (tag 11)
class IntArrayTag : public Tag
{
public:
	std::vector<int_t> data;

	IntArrayTag() {}
	explicit IntArrayTag(std::vector<int_t> &&data) : data(std::move(data)) {}

	void write(std::ostream &os) override;
	void load(std::istream &is) override;

	byte_t getId() const override;
	jstring toString() const override;
};
