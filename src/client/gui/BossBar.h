#pragma once

#include "java/String.h"

// 1.5.2 BossBar: the renderer of a boss fills this in, the gui draws it for 100 frames
namespace BossBar
{
	extern float health;
	extern int_t timer;
	extern jstring name;
	extern bool darkenSky;

	void update(float fraction, const jstring &bossName, bool modifiesSky);
}
