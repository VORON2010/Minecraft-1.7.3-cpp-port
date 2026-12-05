#pragma once

#include "java/Type.h"

class BeaconTileEntity;
class Textures;

// 1.5.2 BeaconRenderer: the light beam over an active beacon
namespace BeaconRenderer
{
	void render(BeaconTileEntity &beacon, long_t levelTime, double x, double y, double z, float a, Textures &textures);
}
