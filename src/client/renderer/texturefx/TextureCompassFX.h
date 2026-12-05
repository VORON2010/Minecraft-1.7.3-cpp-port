#pragma once

#include <cstdint>
#include <vector>

#include "client/renderer/texturefx/TextureFX.h"

class Minecraft;

class TextureCompassFX : public TextureFX
{
private:
	Minecraft &minecraft;
	std::vector<uint32_t> compassIconImageData;

public:
	double rotation = 0.0;
	double rotationDelta = 0.0;

	explicit TextureCompassFX(Minecraft &minecraft);

	void onTick() override;
	// 1.4.7 CompassSprite.tick: needle for any position and yaw (item frames use it)
	void update(double x, double z, double yaw, bool findSpawn, bool instant);
};
