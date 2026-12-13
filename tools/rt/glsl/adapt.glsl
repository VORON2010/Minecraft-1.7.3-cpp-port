#version 330 core
out vec4 outColor;
uniform sampler2D uHdr;
uniform sampler2D uPrev;
uniform float uTopLevel;
uniform float uRate;
uniform float uNight;
uniform float uEyeSky;
void main()
{
	// замер по сетке 8x8 на мелком мипе, середина кадра весит больше, крайние значения отброшены
	float lsum = 0.0, wsum = 0.0;
	for (int y = 0; y < 8; y++)
		for (int x = 0; x < 8; x++)
		{
			vec2 uv = (vec2(x, y) + 0.5) / 8.0;
			vec3 c = textureLod(uHdr, uv, max(uTopLevel - 4.0, 0.0)).rgb;
			float l = clamp(dot(c, vec3(0.2126, 0.7152, 0.0722)), 1e-4, 50.0);
			vec2 q = uv - 0.5;
			float w = exp(-dot(q, q) * 4.0);
			lsum += log(l) * w;
			wsum += w;
		}
	float lum = exp(lsum / wsum);
	// ключ средне-серого; ночью ниже: ночь должна оставаться ночью
	// под землёй (небо у глаза не видно) глаз привыкает слабее: шахта остаётся шахтой
	float cave = 1.0 - smoothstep(0.15, 0.6, uEyeSky);
	float key = 0.15 * mix(1.0, 0.38, uNight) * mix(1.0, 0.55, cave);
	float target = clamp(key / lum, 0.35, mix(12.0, 2.2, cave));
	float prev = texelFetch(uPrev, ivec2(0), 0).r;
	if (prev <= 0.0)
		prev = target;
	outColor = vec4(mix(prev, target, uRate), 0.0, 0.0, 1.0);
}
