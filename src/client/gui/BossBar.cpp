#include "client/gui/BossBar.h"

namespace BossBar
{
	float health = 0.0f;
	int_t timer = 0;
	jstring name;
	bool darkenSky = false;

	void update(float fraction, const jstring &bossName, bool modifiesSky)
	{
		health = fraction;
		timer = 100;
		name = bossName;
		darkenSky = modifiesSky;
	}
}
