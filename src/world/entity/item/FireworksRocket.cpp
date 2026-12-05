#include "world/entity/item/FireworksRocket.h"

#include <cmath>

#include "nbt/CompoundTag.h"
#include "util/Memory.h"
#include "util/Mth.h"
#include "world/level/Level.h"

FireworksRocket::FireworksRocket(Level &level) : Entity(level)
{
	setSize(0.25f, 0.25f);
}

FireworksRocket::FireworksRocket(Level &level, double x, double y, double z, const ItemInstance &stack) : Entity(level)
{
	life = 0;
	setSize(0.25f, 0.25f);
	setPos(x, y, z);
	heightOffset = 0.0f;
	int_t flight = 1;
	if (!stack.isEmpty() && stack.otherTag != nullptr)
	{
		item = stack;
		item.stackSize = 1;
		if (stack.otherTag->contains(u"Fireworks"))
			flight += stack.otherTag->getCompound(u"Fireworks")->getByte(u"Flight");
	}
	xd = random.nextGaussian() * 0.001;
	zd = random.nextGaussian() * 0.001;
	yd = 0.05;
	lifetime = 10 * flight + random.nextInt(6) + random.nextInt(7);
}

void FireworksRocket::lerpMotion(double x, double y, double z)
{
	xd = x;
	yd = y;
	zd = z;
	if (xRotO == 0.0f && yRotO == 0.0f)
	{
		float horizontal = Mth::sqrt(static_cast<float>(x * x + z * z));
		yRotO = yRot = static_cast<float>(std::atan2(x, z) * 180.0 / Mth::PI);
		xRotO = xRot = static_cast<float>(std::atan2(y, static_cast<double>(horizontal)) * 180.0 / Mth::PI);
	}
}

void FireworksRocket::tick()
{
	xo = x;
	yo = y;
	zo = z;
	Entity::tick();
	xd *= 1.15;
	zd *= 1.15;
	yd += 0.04;
	move(xd, yd, zd);
	float horizontal = Mth::sqrt(static_cast<float>(xd * xd + zd * zd));
	yRot = static_cast<float>(std::atan2(xd, zd) * 180.0 / Mth::PI);
	xRot = static_cast<float>(std::atan2(yd, static_cast<double>(horizontal)) * 180.0 / Mth::PI);
	while (xRot - xRotO < -180.0f)
		xRotO -= 360.0f;
	while (xRot - xRotO >= 180.0f)
		xRotO += 360.0f;
	while (yRot - yRotO < -180.0f)
		yRotO -= 360.0f;
	while (yRot - yRotO >= 180.0f)
		yRotO += 360.0f;
	xRot = xRotO + (xRot - xRotO) * 0.2f;
	yRot = yRotO + (yRot - yRotO) * 0.2f;
	if (life == 0)
		level.playSoundAtEntity(*this, u"fireworks.launch", 3.0f, 1.0f);
	++life;
	// in 1.5.2 the client side draws the trail; here the level is both sides
	level.addParticle(u"fireworksSpark", x, y - 0.3, z, random.nextGaussian() * 0.05, -yd * 0.5, random.nextGaussian() * 0.05);
	if (!level.isOnline && life > lifetime)
	{
		std::shared_ptr<CompoundTag> fireworks;
		if (item.otherTag != nullptr && item.otherTag->contains(u"Fireworks"))
			fireworks = item.otherTag->getCompound(u"Fireworks");
		level.addFireworksParticle(x, y, z, xd, yd, zd, fireworks.get());
		remove();
	}
}

void FireworksRocket::addAdditionalSaveData(CompoundTag &tag)
{
	tag.putInt(u"Life", life);
	tag.putInt(u"LifeTime", lifetime);
	if (!item.isEmpty())
	{
		auto itemTag = Util::make_unique<CompoundTag>();
		item.save(*itemTag);
		tag.putCompound(u"FireworksItem", std::move(itemTag));
	}
}

void FireworksRocket::readAdditionalSaveData(CompoundTag &tag)
{
	life = tag.getInt(u"Life");
	lifetime = tag.getInt(u"LifeTime");
	if (tag.contains(u"FireworksItem"))
	{
		auto itemTag = tag.getCompound(u"FireworksItem");
		if (itemTag != nullptr)
		{
			ItemInstance loaded(*itemTag);
			if (!loaded.isEmpty())
				item = loaded;
		}
	}
}
