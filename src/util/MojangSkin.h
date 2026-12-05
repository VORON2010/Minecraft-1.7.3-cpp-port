#pragma once

#include <string>
#include <vector>

#include "java/Type.h"

namespace MojangSkin
{
	/// скин игрока с лицензией по нику: профиль у Mojang -> ссылка на скин -> PNG.
	/// @return байты PNG (64x64 или 64x32), пусто, если ника нет или сети нет
	std::vector<byte_t> fetch(const std::string &name);
}
