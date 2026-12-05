#pragma once

#include "client/model/ModelPart.h"
#include "java/String.h"

class SkullTileEntity;
class Textures;

// 1.5.2 SkullModel
class SkullModel
{
public:
	ModelPart skull;

	SkullModel(int_t u, int_t v, int_t texW, int_t texH);
	void render(float yaw, float pitch, float scale);
};

// 1.5.2 SkullRenderer
namespace SkullRenderer
{
	void render(float x, float y, float z, int_t data, float rotation, int_t skullType, const jstring &name, Textures &textures);
	void render(SkullTileEntity &skull, int_t data, double x, double y, double z, Textures &textures);
}
