#pragma once

#include "java/Type.h"
#include "java/Random.h"

class Level;

class Feature
{
protected:
	// 1.5.2: деревья из саженцев ставят блоки с обновлением соседей, при генерации - без
	bool doUpdate = false;

	void setBlock(Level &level, int_t x, int_t y, int_t z, int_t tile, int_t data = 0);

public:
	Feature() {}
	explicit Feature(bool doUpdate) : doUpdate(doUpdate) {}
	virtual ~Feature() {}
	
	virtual bool place(Level &level, Random &random, int_t x, int_t y, int_t z) = 0;
	virtual void init(double v0, double v1, double v2) {}
};
