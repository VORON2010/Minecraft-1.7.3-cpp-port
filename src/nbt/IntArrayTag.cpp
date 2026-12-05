#include "nbt/IntArrayTag.h"

#include <stdexcept>
#include <string>

#include "java/IOUtil.h"

void IntArrayTag::write(std::ostream &os)
{
	IOUtil::writeInt(os, static_cast<int_t>(data.size()));
	for (int_t value : data)
		IOUtil::writeInt(os, value);
	if (!os)
		throw std::runtime_error("java.io.IOException: write failed");
}

void IntArrayTag::load(std::istream &is)
{
	int_t size = IOUtil::readInt(is);
	if (size < 0)
		throw std::runtime_error("java.lang.NegativeArraySizeException");
	data.resize(static_cast<size_t>(size));
	for (int_t i = 0; i < size; ++i)
		data[static_cast<size_t>(i)] = IOUtil::readInt(is);
	if (is.bad() || (is.fail() && !is.eof()))
		throw std::runtime_error("java.io.IOException: read failed");
}

byte_t IntArrayTag::getId() const
{
	return TAG_Int_Array;
}

jstring IntArrayTag::toString() const
{
	return u"[" + String::fromUTF8(std::to_string(data.size())) + u" ints]";
}
