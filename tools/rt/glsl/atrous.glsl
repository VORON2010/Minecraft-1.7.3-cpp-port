// шумодав непрямого света: à-trous с краями по плоскости, нормали и яркости (как SVGF).
// шаг uStep = 1, 2, 4; копится в половинном разрешении
uniform sampler2D uSrc;
uniform int uStep;

float lumA(vec3 c) { return dot(c, vec3(0.2126, 0.7152, 0.0722)); }

void main()
{
	ivec2 pix = ivec2(gl_FragCoord.xy);
	ivec2 res = textureSize(uSrc, 0);
	vec4 c = texelFetch(uSrc, pix, 0);
	vec4 gb = texelFetch(uGeom, pix, 0);
	if (gb.x <= 0.0)
	{
		outColor = c;
		return;
	}
	vec3 eyeRel = (uInvView * vec4(0.0, 0.0, 0.0, 1.0)).xyz;
	vec3 wp = eyeRel + viewDirAt((vec2(pix) + 0.5) / vec2(res)) * gb.x;
	float lc = lumA(c.rgb);
	// шум вокруг на той же поверхности: с ним сравнивается разница яркости
	float m1 = 0.0, m2 = 0.0, mn = 0.0;
	for (int k = 0; k < 9; ++k)
	{
		ivec2 q = clamp(pix + ivec2(k % 3 - 1, k / 3 - 1), ivec2(0), res - 1);
		vec4 g = texelFetch(uGeom, q, 0);
		if (g.x <= 0.0 || dot(g.yzw, gb.yzw) < 0.8)
			continue;
		float l = lumA(texelFetch(uSrc, q, 0).rgb);
		m1 += l;
		m2 += l * l;
		mn += 1.0;
	}
	m1 /= max(mn, 1.0);
	float sigma = sqrt(max(m2 / max(mn, 1.0) - m1 * m1, 0.0));
	// накопленное за много кадров уже чистое: фильтр слабее
	float sK = mix(2.5, 1.2, clamp(c.a / 30.0, 0.0, 1.0));
	const float kw[3] = float[](3.0 / 8.0, 1.0 / 4.0, 1.0 / 16.0);
	vec3 sum = vec3(0.0);
	float wsum = 0.0;
	for (int dy = -2; dy <= 2; ++dy)
		for (int dx = -2; dx <= 2; ++dx)
		{
			ivec2 q = pix + ivec2(dx, dy) * uStep;
			if (any(lessThan(q, ivec2(0))) || any(greaterThanEqual(q, res)))
				continue;
			vec4 g = texelFetch(uGeom, q, 0);
			if (g.x <= 0.0)
				continue;
			vec4 s = texelFetch(uSrc, q, 0);
			vec3 wq = eyeRel + viewDirAt((vec2(q) + 0.5) / vec2(res)) * g.x;
			float w = kw[abs(dx)] * kw[abs(dy)];
			w *= pow(max(dot(gb.yzw, g.yzw), 0.0), 32.0);
			float planeDist = abs(dot(gb.yzw, wq - wp));
			w *= exp(-planeDist / (0.004 * gb.x * float(uStep) + 0.03));
			float ls = lumA(s.rgb);
			w *= exp(-abs(lc - ls) / (sigma * sK + 0.02 * (lc + ls) + 1e-4));
			sum += s.rgb * w;
			wsum += w;
		}
	outColor = vec4(wsum > 0.0 ? sum / wsum : c.rgb, c.a);
}
