#pragma once

#include "java/Type.h"

// ячейки terrain.png для блоков 1.5.2 (редстоун и кварц). атлас 256x512: 256..511 - нижняя половина.
// раскладка совпадает с tools/res152/redstone.py
namespace TerrainCells152
{
	constexpr int_t HOPPER = 187;
	constexpr int_t HOPPER_TOP = 188;
	constexpr int_t HOPPER_INSIDE = 189;
	constexpr int_t COMPARATOR = 190;
	constexpr int_t COMPARATOR_LIT = 191;
	constexpr int_t DROPPER_FRONT = 217;
	constexpr int_t DROPPER_FRONT_VERTICAL = 218;
	constexpr int_t DISPENSER_FRONT_VERTICAL = 219;
	constexpr int_t DAYLIGHT_DETECTOR_TOP = 220;
	constexpr int_t DAYLIGHT_DETECTOR_SIDE = 221;
	constexpr int_t ACTIVATOR_RAIL = 233;
	constexpr int_t ACTIVATOR_RAIL_POWERED = 234;
	constexpr int_t REDSTONE_BLOCK = 235;
	constexpr int_t COMMAND_BLOCK = 236;
	constexpr int_t NETHER_QUARTZ_ORE = 256;
	constexpr int_t QUARTZ_SIDE = 257;
	constexpr int_t QUARTZ_TOP = 258;
	constexpr int_t QUARTZ_BOTTOM = 259;
	constexpr int_t QUARTZ_CHISELED = 260;
	constexpr int_t QUARTZ_CHISELED_TOP = 261;
	constexpr int_t QUARTZ_LINES = 262;
	constexpr int_t QUARTZ_LINES_TOP = 263;
}

// ячейки gui/items.png
namespace ItemCells152
{
	constexpr int_t HOPPER = 193;
	constexpr int_t COMPARATOR = 194;
	constexpr int_t MINECART_HOPPER = 195;
	constexpr int_t MINECART_TNT = 196;
	constexpr int_t NETHER_QUARTZ = 197;
}
