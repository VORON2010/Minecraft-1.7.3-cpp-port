#pragma once

// шейдеры графики. первый проход (FRAGMENT) собирает кадр в линейном HDR: своё небо и облака,
// тёплое солнце и холодные тени, прозрачная вода с дном, преломлением и отражениями, дымка, лучи
// солнца. второй (FINAL) добавляет свечение ярких мест (из мип-уровней HDR-кадра), тональную кривую
// и цвет.
//
// мир лежит в 3D-текстуре uVox (256 x 128 x 256 блоков вокруг игрока, по модулю 256 по x и z):
// r = id блока, g = data, b = небесный свет << 4 | свет блоков. по ней идут лучи теней и отражения
// того, чего нет на экране. координаты считаются от блока камеры uCamBlock, чтобы float не терял
// точность далеко от нуля.

namespace rtshaders
{
	static const char *VERTEX = R"(#version 330 core
out vec2 vUv;
void main()
{
	vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
	vUv = p;
	gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)";

	static const char *FRAGMENT = R"(#version 330 core
in vec2 vUv;
out vec4 outColor;

uniform sampler2D uScene;
uniform sampler2D uDepth;
uniform sampler2D uOpaque;
uniform sampler2D uOpaqueDepth;
uniform usampler3D uVox;
uniform usampler2D uLut;
uniform sampler2D uAtlas;
uniform sampler3D uNoise;

uniform mat4 uInvProj;
uniform mat4 uInvView;
uniform mat4 uViewProj;
uniform ivec3 uCamBlock;
uniform vec3 uCamFrac;
uniform vec3 uSunDir;
uniform vec3 uSkyColor;
uniform vec3 uFogColor;
uniform vec2 uFogRange;
uniform float uFogDensity;
uniform float uRain;
uniform float uTime;
uniform int uUnderwater;
uniform vec2 uTexel;
uniform int uFrame;
uniform int uDimension;

const uint F_OPAQUE = 1u;
const uint F_WATER = 2u;
const uint F_ALPHA = 4u;
const uint F_EMISSIVE = 8u;
const uint F_TINT = 16u;
const uint F_CUBE = 32u;
const uint F_GRASS = 64u;
const uint F_LEAF = 128u;

const vec3 GRASS_TINT = vec3(0.49, 0.74, 0.30);
const vec3 LEAF_TINT = vec3(0.38, 0.62, 0.22);
const float CLOUD_BOTTOM = 136.0;
const float CLOUD_TOP = 168.0;

vec3 toLin(vec3 c) { return pow(max(c, 0.0), vec3(2.2)); }

// ---------------------------------------------------------------- время суток

float sunUp() { return uSunDir.y; }
float dayK() { return smoothstep(-0.16, 0.30, uSunDir.y); }
// закат короткий: только пока солнце у самого горизонта
float sunsetK() { return (1.0 - smoothstep(0.0, 0.28, uSunDir.y)) * smoothstep(-0.20, -0.02, uSunDir.y); }

vec3 sunLight()
{
	// белое днём, оранжевое на закате
	vec3 noon = vec3(1.0, 0.93, 0.82);
	vec3 low = vec3(1.0, 0.52, 0.24);
	vec3 c = mix(low, noon, smoothstep(0.02, 0.45, uSunDir.y));
	// у горизонта солнце гаснет до нуля, поэтому смена солнца на луну не видна
	return c * smoothstep(-0.01, 0.14, uSunDir.y) * (1.0 - 0.75 * uRain);
}

vec3 moonLight()
{
	return vec3(0.22, 0.27, 0.40) * smoothstep(0.01, 0.20, -uSunDir.y) * (1.0 - 0.6 * uRain);
}

vec3 lightDir() { return uSunDir.y >= 0.0 ? uSunDir : -uSunDir; }
vec3 lightColor() { return uSunDir.y >= 0.0 ? sunLight() : moonLight(); }

// ---------------------------------------------------------------- небо

vec3 atmosphere(vec3 d)
{
	float h = clamp(d.y, 0.0, 1.0);
	float g = pow(1.0 - h, 3.0);
	vec2 flatD = normalize(d.xz + vec2(1e-4));
	vec2 flatS = normalize(uSunDir.xz + vec2(1e-4));
	float toward = pow(dot(flatD, flatS) * 0.5 + 0.5, 3.0);
	// солнце в зените: сторона не определена, без этого оттенок горизонта перескакивает
	toward = mix(0.125, toward, smoothstep(0.0, 0.35, length(uSunDir.xz)));

	// рэлеевское небо: насыщенный синий вверху, светлеет и белеет к горизонту, теплее в сторону солнца
	vec3 zenith = toLin(vec3(0.17, 0.37, 0.80));
	vec3 horizon = mix(toLin(vec3(0.62, 0.77, 0.93)), toLin(vec3(0.80, 0.84, 0.88)), toward * 0.5);
	vec3 dayC = mix(zenith, horizon, pow(1.0 - h, 4.0)) * 0.9;
	vec3 nightC = mix(toLin(vec3(0.025, 0.035, 0.07)), toLin(vec3(0.075, 0.09, 0.14)), g);
	// сумерки: верх просто темнеет в синий, тёплое только низко над горизонтом и в сторону солнца
	vec3 duskTop = toLin(vec3(0.16, 0.22, 0.40));
	vec3 duskLow = mix(toLin(vec3(0.55, 0.50, 0.55)), toLin(vec3(0.98, 0.60, 0.32)), toward);
	vec3 setC = mix(duskTop, duskLow, pow(1.0 - h, 5.0));

	vec3 c = mix(nightC, dayC, dayK());
	c = mix(c, setC, sunsetK() * mix(0.55, 1.0, pow(1.0 - h, 2.0)));
	// своя палитра для погоды и биомов: чуть от цвета неба игры
	c = mix(c, toLin(uSkyColor), 0.06 * dayK());
	float lum = dot(c, vec3(0.3, 0.59, 0.11));
	c = mix(c, vec3(lum) * 0.55, uRain * 0.8);

	float s = max(dot(d, uSunDir), 0.0);
	c += sunLight() * (pow(s, 24.0) * 0.10 + pow(s, 160.0) * 0.35) * (1.0 + 0.8 * sunsetK());
	if (d.y < 0.0)
		c = mix(c, c * 0.55, smoothstep(0.0, -0.3, d.y));
	return c;
}

vec3 sunDisc(vec3 d)
{
	float s = dot(d, uSunDir);
	float core = smoothstep(0.99930, 0.99950, s);
	float limb = mix(0.55, 1.0, sqrt(clamp((s - 0.99930) / 0.0007, 0.0, 1.0)));
	float corona = pow(max(s, 0.0), 2500.0) * 3.0 + pow(max(s, 0.0), 300.0) * 0.6;
	return sunLight() * (core * limb * 45.0 + corona);
}

vec3 moonGlow(vec3 d)
{
	float night = smoothstep(0.0, 0.2, -uSunDir.y) * (1.0 - uRain);
	float m = max(dot(d, -uSunDir), 0.0);
	// сам диск луны рисует игра, здесь только ореол вокруг
	return vec3(0.55, 0.65, 0.9) * (pow(m, 40.0) * 0.12 + pow(m, 6.0) * 0.03) * night;
}

const vec3 GLASS_COLORS[16] = vec3[16](
	vec3(0.98, 1.0, 1.0), vec3(0.98, 0.5, 0.11), vec3(0.78, 0.31, 0.74), vec3(0.23, 0.70, 0.85),
	vec3(1.0, 0.85, 0.24), vec3(0.50, 0.78, 0.12), vec3(0.95, 0.55, 0.67), vec3(0.28, 0.31, 0.32),
	vec3(0.62, 0.62, 0.59), vec3(0.09, 0.61, 0.61), vec3(0.54, 0.20, 0.72), vec3(0.24, 0.27, 0.67),
	vec3(0.51, 0.33, 0.20), vec3(0.37, 0.49, 0.09), vec3(0.69, 0.18, 0.15), vec3(0.11, 0.11, 0.13));

)"
	R"(// ---------------------------------------------------------------- мир

uvec4 vox(ivec3 rel)
{
	ivec3 c = uCamBlock + rel;
	if (c.y < 0 || c.y > 127 || abs(rel.x) >= 120 || abs(rel.z) >= 120)
		return uvec4(0u, 0u, 0xF0u, 0u);
	return texelFetch(uVox, ivec3(c.x & 255, c.y, c.z & 255), 0);
}

uvec4 lut(uvec4 v) { return texelFetch(uLut, ivec2(int(v.r), int(v.g & 15u)), 0); }
uint faceTex(uvec4 L, vec3 n) { return n.y > 0.5 ? L.r : (n.y < -0.5 ? L.b : L.g); }

vec2 faceUv(vec3 f, vec3 n)
{
	if (abs(n.y) > 0.5)
		return f.xz;
	if (abs(n.x) > 0.5)
		return vec2(n.x > 0.0 ? 1.0 - f.z : f.z, 1.0 - f.y);
	return vec2(n.z > 0.0 ? f.x : 1.0 - f.x, 1.0 - f.y);
}

vec4 atlas(uint idx, vec2 uv)
{
	int ts = textureSize(uAtlas, 0).x / 16;
	ivec2 cell = ivec2(int(idx) & 15, int(idx) >> 4);
	ivec2 p = cell * ts + clamp(ivec2(uv * float(ts)), ivec2(0), ivec2(ts - 1));
	return texelFetch(uAtlas, p, 0);
}

struct Hit
{
	bool hit;
	float t;
	ivec3 cell;
	vec3 n;
	uvec4 v;
};

// луч по клеткам. листва и стекло пропускают свет там, где их текстура прозрачна.
Hit trace(vec3 ro, vec3 rd, float maxT, int maxSteps)
{
	Hit h;
	h.hit = false;
	h.t = maxT;
	ivec3 cell = ivec3(floor(ro));
	ivec3 stp = ivec3(sign(rd));
	vec3 inv = vec3(abs(rd.x) > 1e-6 ? 1.0 / rd.x : 1e30, abs(rd.y) > 1e-6 ? 1.0 / rd.y : 1e30, abs(rd.z) > 1e-6 ? 1.0 / rd.z : 1e30);
	vec3 tDelta = abs(inv);
	vec3 tMax = (vec3(cell) + max(vec3(stp), 0.0) - ro) * inv;
	tMax = vec3(stp.x == 0 ? 1e30 : tMax.x, stp.y == 0 ? 1e30 : tMax.y, stp.z == 0 ? 1e30 : tMax.z);
	vec3 n = vec3(0.0);
	float t = 0.0;
	for (int i = 0; i < maxSteps; i++)
	{
		if (i > 0)
		{
			uvec4 v = vox(cell);
			if (v.r != 0u)
			{
				uvec4 L = lut(v);
				if ((L.a & (F_OPAQUE | F_CUBE)) != 0u)
				{
					bool solid = true;
					if ((L.a & F_ALPHA) != 0u && (L.a & F_TINT) == 0u)
						solid = atlas(faceTex(L, n), faceUv(ro + rd * t - vec3(cell), n)).a > 0.5;
					if (solid)
					{
						h.hit = true;
						h.t = t;
						h.cell = cell;
						h.n = n;
						h.v = v;
						return h;
					}
				}
			}
		}
		if (tMax.x < tMax.y && tMax.x < tMax.z)
		{
			t = tMax.x;
			tMax.x += tDelta.x;
			cell.x += stp.x;
			n = vec3(-float(stp.x), 0.0, 0.0);
		}
		else if (tMax.y < tMax.z)
		{
			t = tMax.y;
			tMax.y += tDelta.y;
			cell.y += stp.y;
			n = vec3(0.0, -float(stp.y), 0.0);
		}
		else
		{
			t = tMax.z;
			tMax.z += tDelta.z;
			cell.z += stp.z;
			n = vec3(0.0, 0.0, -float(stp.z));
		}
		if (t > maxT)
			break;
		int wy = uCamBlock.y + cell.y;
		if ((wy < 0 && rd.y <= 0.0) || (wy > 127 && rd.y >= 0.0))
			break;
	}
	return h;
}

)"
	R"(// сколько света солнца доходит по лучу: 0 - тень, цвет - сквозь цветное стекло
vec3 shadowTrace(vec3 ro, vec3 rd, float maxT)
{
	vec3 trans = vec3(1.0);
	ivec3 cell = ivec3(floor(ro));
	ivec3 stp = ivec3(sign(rd));
	vec3 inv = vec3(abs(rd.x) > 1e-6 ? 1.0 / rd.x : 1e30, abs(rd.y) > 1e-6 ? 1.0 / rd.y : 1e30, abs(rd.z) > 1e-6 ? 1.0 / rd.z : 1e30);
	vec3 tDelta = abs(inv);
	vec3 tMax = (vec3(cell) + max(vec3(stp), 0.0) - ro) * inv;
	tMax = vec3(stp.x == 0 ? 1e30 : tMax.x, stp.y == 0 ? 1e30 : tMax.y, stp.z == 0 ? 1e30 : tMax.z);
	vec3 n = vec3(0.0);
	float t = 0.0;
	int lastTint = -1;
	for (int i = 0; i < 170; i++)
	{
		if (i > 0)
		{
			uvec4 v = vox(cell);
			if (v.r != 0u)
			{
				uvec4 L = lut(v);
				if ((L.a & F_TINT) != 0u)
				{
					// стенка из одного цвета красит один раз, а не каждый блок до черноты
					int c = int(v.g & 15u);
					if (c != lastTint)
					{
						vec3 g = GLASS_COLORS[c];
						trans *= mix(vec3(1.0), g / max(max(g.r, g.g), max(g.b, 0.05)), 0.9) * 0.9;
						lastTint = c;
					}
				}
				else if ((L.a & (F_OPAQUE | F_CUBE)) != 0u)
				{
					bool solid = true;
					if ((L.a & F_ALPHA) != 0u)
						solid = atlas(faceTex(L, n), faceUv(ro + rd * t - vec3(cell), n)).a > 0.5;
					if (solid)
						return vec3(0.0);
				}
				else
					lastTint = -1;
			}
			else
				lastTint = -1;
		}
		if (tMax.x < tMax.y && tMax.x < tMax.z)
		{
			t = tMax.x;
			tMax.x += tDelta.x;
			cell.x += stp.x;
			n = vec3(-float(stp.x), 0.0, 0.0);
		}
		else if (tMax.y < tMax.z)
		{
			t = tMax.y;
			tMax.y += tDelta.y;
			cell.y += stp.y;
			n = vec3(0.0, -float(stp.y), 0.0);
		}
		else
		{
			t = tMax.z;
			tMax.z += tDelta.z;
			cell.z += stp.z;
			n = vec3(0.0, 0.0, -float(stp.z));
		}
		if (t > maxT)
			break;
		int wy = uCamBlock.y + cell.y;
		if ((wy < 0 && rd.y <= 0.0) || (wy > 127 && rd.y >= 0.0))
			break;
	}
	return trans;
}

)"
	R"(// цвет света блоков у точки: ищет источники рядом. обычные (факел, лава, светокамень,
// огонь, печь) дают тёплый оранжевый, красные (красный факел, руда, повторитель) - красноватый
float gGlowWarm = 0.0, gGlowRed = 0.0;
// p - точка (от блока камеры). вес источника по настоящему расстоянию до его центра,
// плавно до нуля к краю радиуса: цвет меняется без ступенек по блокам
)"
	R"(// свет блоков в точке, плавно между клетками (как сглаженное освещение): среднее по 8 соседним
// клеткам с весами по положению, сплошные блоки не считаются - у стены не темнеет
// .x - свет блоков, .y - небесный, оба 0..1
vec2 smoothLight(vec3 p)
{
	vec3 q = p - 0.5;
	ivec3 b = ivec3(floor(q));
	vec3 f = q - vec3(b);
	vec2 sum = vec2(0.0);
	float wsum = 0.0;
	for (int i = 0; i < 8; i++)
	{
		ivec3 o = ivec3(i & 1, (i >> 1) & 1, (i >> 2) & 1);
		uvec4 v = vox(b + o);
		if (v.r != 0u && (lut(v).a & F_OPAQUE) != 0u)
			continue;
		vec3 w3 = mix(1.0 - f, f, vec3(o));
		float w = w3.x * w3.y * w3.z + 1e-4;
		sum += vec2(float(v.b & 15u), float(v.b >> 4u)) * w;
		wsum += w;
	}
	return wsum > 0.0 ? sum / wsum / 15.0 : vec2(0.0);
}

vec3 blockLightColor(vec3 p)
{
	ivec3 c = ivec3(floor(p));
	float warm = 0.0, red = 0.0;
	for (int dy = -3; dy <= 3; dy++)
		for (int dz = -3; dz <= 3; dz++)
			for (int dx = -3; dx <= 3; dx++)
			{
				ivec3 cell = c + ivec3(dx, dy, dz);
				uint id = vox(cell).r;
				if (id == 0u)
					continue;
				vec3 d = vec3(cell) + 0.5 - p;
				float d2 = dot(d, d);
				// красный факел светит на 7, обычный на 14: красный вес сильнее, иначе рядом с обычным его не видно
				if (id == 76u || id == 74u || id == 94u)
					red += 2.5 / (1.0 + d2 * 0.8) * smoothstep(3.6, 1.0, sqrt(d2));
				else if (id == 50u || id == 89u || id == 91u || id == 10u || id == 11u || id == 51u || id == 62u)
					warm += 1.0 / (1.0 + d2 * 0.5) * smoothstep(3.6, 0.5, sqrt(d2));
			}
	gGlowWarm = warm;
	gGlowRed = red / 2.5;
	vec3 warmC = vec3(1.75, 0.95, 0.42);
	if (red <= 0.0)
		return warmC;
	return mix(warmC, vec3(1.45, 0.45, 0.34), red / (red + warm));
}

)"
	R"(// блок, в который попал луч, освещённый по-простому (для отражений за краем экрана)
vec3 shadeHit(Hit h, vec3 ro, vec3 rd)
{
	uvec4 L = lut(h.v);
	vec3 hp = ro + rd * h.t;
	vec3 c = atlas(faceTex(L, h.n), faceUv(hp - vec3(h.cell), h.n)).rgb;
	if ((L.a & F_GRASS) != 0u && h.n.y > 0.5)
		c *= GRASS_TINT;
	if ((L.a & F_LEAF) != 0u)
		c *= LEAF_TINT;
	if ((L.a & F_TINT) != 0u)
		c *= GLASS_COLORS[int(h.v.g & 15u)];
	if (h.v.r == 251u)
		c = vec3(0.85) * GLASS_COLORS[int(h.v.g & 15u)];
	c = toLin(c);
	uvec4 air = vox(h.cell + ivec3(h.n));
	float sky = float(air.b >> 4u) / 15.0;
	float blk = float(air.b & 15u) / 15.0;
	vec3 amb = atmosphere(vec3(0.0, 1.0, 0.0)) * 0.9 * sky + vec3(1.0, 0.7, 0.4) * blk * blk * 0.8 + 0.01;
	vec3 sun = lightColor() * max(dot(h.n, lightDir()), 0.0) * sky;
	if ((L.a & F_EMISSIVE) != 0u)
		return c * 2.0;
	return c * (amb + sun * 1.6);
}

)"
	R"(// ---------------------------------------------------------------- облака

float hash12(vec2 p)
{
	vec3 p3 = fract(vec3(p.xyx) * 0.1031);
	p3 += dot(p3, p3.yzx + 33.33);
	return fract((p3.x + p3.y) * p3.z);
}

float ign(vec2 px)
{
	return fract(52.9829189 * fract(dot(px, vec2(0.06711056, 0.00583715))));
}

float cloudDensity(vec3 p)
{
	float h = (float(uCamBlock.y) + p.y - CLOUD_BOTTOM) / (CLOUD_TOP - CLOUD_BOTTOM);
	if (h < 0.0 || h > 1.0)
		return 0.0;
	vec2 xz = vec2(uCamBlock.xz & 4095) + p.xz + vec2(uTime * 1.2, uTime * 0.3);
	float macro = texture(uNoise, vec3(xz.x * (2.0 / 4096.0) + 0.31, 0.37, xz.y * (3.0 / 4096.0) + 0.11)).r;
	float macro2 = texture(uNoise, vec3(xz.y * (7.0 / 4096.0) + 0.7, 0.81, xz.x * (9.0 / 4096.0))).r;
	float base = texture(uNoise, vec3(xz.x * (26.0 / 4096.0), h * 0.22, xz.y * (26.0 / 4096.0))).r * 0.62
		+ texture(uNoise, vec3(xz.y * (15.0 / 4096.0) + 0.5, h * 0.15 + 0.4, xz.x * (15.0 / 4096.0) + 0.2)).r * 0.38;
	// кучевые: плоское дно, верхушки разной высоты
	float shape = smoothstep(0.0, 0.12, h) * smoothstep(1.0, mix(0.2, 0.65, macro2), h);
	float coverage = mix(0.62, 0.36, uRain) - (macro - 0.5) * 0.55 - (macro2 - 0.5) * 0.18;
	float d = (base - coverage) * 3.5 * shape;
	if (d <= 0.0)
		return 0.0;
	float detail = texture(uNoise, vec3(xz.x * (107.0 / 4096.0), h * 0.9 + uTime * 0.008, xz.y * (107.0 / 4096.0))).r;
	return clamp(d - (1.0 - detail) * 0.28, 0.0, 1.0);
}

vec4 clouds(vec3 eye, vec3 dir, float tEnd, float jitter)
{
	float eyeY = float(uCamBlock.y) + eye.y;
	if (abs(dir.y) < 1e-4)
		return vec4(0.0, 0.0, 0.0, 1.0);
	float ta = (CLOUD_BOTTOM - eyeY) / dir.y;
	float tb = (CLOUD_TOP - eyeY) / dir.y;
	float t0 = max(min(ta, tb), 0.0);
	float t1 = min(max(ta, tb), min(tEnd, t0 + 260.0));
	if (t1 <= t0)
		return vec4(0.0, 0.0, 0.0, 1.0);

	const int STEPS = 18;
	float dt = (t1 - t0) / float(STEPS);
	float T = 1.0;
	vec3 L = vec3(0.0);
	vec3 ld = lightDir();
	vec3 lc = lightColor();
	vec3 ambient = atmosphere(vec3(0.0, 1.0, 0.0)) * 0.9 + atmosphere(normalize(vec3(dir.x, 0.05, dir.z))) * 0.3;
	float mu = dot(dir, ld);
	float phase = 0.55 + 1.6 * pow(max(mu, 0.0), 8.0) + 0.25 * pow(max(-mu, 0.0), 2.0);
	for (int i = 0; i < STEPS; i++)
	{
		vec3 p = eye + dir * (t0 + (float(i) + jitter) * dt);
		float d = cloudDensity(p);
		if (d <= 0.0)
			continue;
		float od = 0.0;
		for (int j = 1; j <= 3; j++)
			od += cloudDensity(p + ld * float(j) * 5.5) * 1.33;
		float lightT = exp(-od * 1.4);
		float powder = 1.0 - exp(-d * 5.0);
		vec3 c = lc * lightT * powder * phase * 3.0 + ambient * mix(0.55, 1.0, (float(uCamBlock.y) + p.y - CLOUD_BOTTOM) / (CLOUD_TOP - CLOUD_BOTTOM));
		c *= mix(1.0, 0.4, uRain);
		float a = 1.0 - exp(-d * dt * 0.25);
		L += T * a * c;
		T *= 1.0 - a;
		if (T < 0.03)
			break;
	}
	float fade = exp(-t0 / 700.0) * smoothstep(0.015, 0.09, abs(dir.y));
	return vec4(L * fade, mix(1.0, T, fade));
}

)"
	R"(// ---------------------------------------------------------------- вода

float waveHeight(vec2 p)
{
	float t = uTime;
	float h = 0.0;
	h += sin(dot(p, vec2(0.8, 0.6)) * 1.1 + t * 1.4) * 0.04;
	h += sin(dot(p, vec2(-0.5, 0.85)) * 1.9 + t * 1.9) * 0.025;
	h += sin(dot(p, vec2(0.95, -0.3)) * 3.3 + t * 2.7) * 0.012;
	h += (texture(uNoise, vec3(p * (92.0 / 1024.0) + vec2(t * 0.04, 0.0), t * 0.015)).r - 0.5) * 0.14;
	h += (texture(uNoise, vec3(p * (317.0 / 1024.0) - vec2(0.0, t * 0.06), t * 0.02)).r - 0.5) * 0.05;
	return h;
}

// каустика: тонкие светлые жилки, изогнутые шумом и бегущие со временем
float caustic(vec2 p)
{
	float t = uTime;
	float n1 = texture(uNoise, vec3(p * 0.09 + vec2(t * 0.02, 0.0), t * 0.01)).r;
	float n2 = texture(uNoise, vec3(p * 0.13 - vec2(0.0, t * 0.025), 0.37 + t * 0.012)).r;
	float a = abs(sin((p.x * 0.9 + p.y * 0.4) * 2.0 + n1 * 9.0 + t * 0.8));
	float b = abs(sin((p.y * 0.9 - p.x * 0.5) * 2.0 + n2 * 9.0 - t * 0.7));
	return pow(1.0 - a, 5.0) + pow(1.0 - b, 5.0);
}

vec3 waveNormal(vec2 p, float strength)
{
	const float e = 0.06;
	float h = waveHeight(p);
	float dx = (waveHeight(p + vec2(e, 0.0)) - h) / e;
	float dz = (waveHeight(p + vec2(0.0, e)) - h) / e;
	return normalize(vec3(-dx * strength, 1.0, -dz * strength));
}

)"
	R"(// ---------------------------------------------------------------- Энд

// В Энде нет солнца: ровный пыльный купол, светлее к горизонту, свет рассеянный сверху.
const vec3 END_UP = vec3(-0.30, 0.90, 0.31);   // где купол светлее всего, от него мягкие тени

vec3 endSky(vec3 dir)
{
	vec3 low = toLin(vec3(0.47, 0.43, 0.49));
	vec3 high = toLin(vec3(0.27, 0.24, 0.32));
	vec3 c = mix(low, high, smoothstep(-0.05, 0.75, dir.y));
	// снизу, под островом, темнее
	c *= mix(0.6, 1.0, smoothstep(-0.6, 0.0, dir.y));
	// большие медленные разводы, еле заметные
	float n = texture(uNoise, dir * 0.55 + vec3(uTime * 0.0012, 0.19, 0.37)).r;
	return c * (0.9 + 0.2 * n);
}

)"
	R"(// ---------------------------------------------------------------- кадр

vec3 relFrom(vec2 uv, float depth)
{
	vec4 v = uInvProj * vec4(uv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
	v /= v.w;
	return (uInvView * vec4(v.xyz, 1.0)).xyz;
}

vec3 axisOf(vec3 n)
{
	vec3 a = abs(n);
	if (a.x > a.y && a.x > a.z)
		return vec3(sign(n.x), 0.0, 0.0);
	if (a.y > a.z)
		return vec3(0.0, sign(n.y), 0.0);
	return vec3(0.0, 0.0, sign(n.z));
}

vec3 normalAt(vec2 uv, sampler2D depthTex, vec3 rel, float depth, vec3 dir)
{
	float d1 = texture(depthTex, uv + vec2(uTexel.x, 0.0)).r;
	float d2 = texture(depthTex, uv - vec2(uTexel.x, 0.0)).r;
	float d3 = texture(depthTex, uv + vec2(0.0, uTexel.y)).r;
	float d4 = texture(depthTex, uv - vec2(0.0, uTexel.y)).r;
	vec3 dx = abs(d1 - depth) < abs(d2 - depth) ? relFrom(uv + vec2(uTexel.x, 0.0), d1) - rel : rel - relFrom(uv - vec2(uTexel.x, 0.0), d2);
	vec3 dy = abs(d3 - depth) < abs(d4 - depth) ? relFrom(uv + vec2(0.0, uTexel.y), d3) - rel : rel - relFrom(uv - vec2(0.0, uTexel.y), d4);
	vec3 n = normalize(cross(dx, dy));
	return dot(n, dir) > 0.0 ? -n : n;
}

// отражение по экрану: шаги по лучу, сравнение с глубиной кадра без воды.
// .a = 1 там, где нашлось
vec4 screenReflect(vec3 relStart, vec3 r, vec3 eyeRel)
{
	float t = 0.4;
	vec3 prev = relStart;
	for (int i = 0; i < 28; i++)
	{
		vec3 q = relStart + r * t;
		vec4 clip = uViewProj * vec4(q, 1.0);
		if (clip.w <= 0.0)
			break;
		vec2 uv = clip.xy / clip.w * 0.5 + 0.5;
		if (uv.x < 0.0 || uv.y < 0.0 || uv.x > 1.0 || uv.y > 1.0)
			break;
		float sd = texture(uOpaqueDepth, uv).r;
		float qd = length(q - eyeRel);
		float sdist = sd >= 0.99999 ? 1e9 : length(relFrom(uv, sd) - eyeRel);
		if (qd > sdist && qd - sdist < 1.2 + t * 0.12)
		{
			// уточнение половинным делением
			vec3 a = prev, b = q;
			for (int k = 0; k < 5; k++)
			{
				vec3 m = (a + b) * 0.5;
				vec4 cm = uViewProj * vec4(m, 1.0);
				vec2 um = cm.xy / cm.w * 0.5 + 0.5;
				float dm = texture(uOpaqueDepth, um).r;
				float sm = dm >= 0.99999 ? 1e9 : length(relFrom(um, dm) - eyeRel);
				if (length(m - eyeRel) > sm)
					b = m;
				else
					a = m;
			}
			vec4 cb = uViewProj * vec4(b, 1.0);
			vec2 ub = cb.xy / cb.w * 0.5 + 0.5;
			vec2 edge = smoothstep(0.0, 0.08, ub) * smoothstep(1.0, 0.92, ub);
			return vec4(toLin(texture(uOpaque, ub).rgb), edge.x * edge.y);
		}
		prev = q;
		t *= 1.17;
	}
	return vec4(0.0);
}

)"
	R"(void main()
{
	float depth = texture(uDepth, vUv).r;
	float opaqueDepth = texture(uOpaqueDepth, vUv).r;
	vec3 sceneGamma = texture(uScene, vUv).rgb;
	vec3 sceneLin = toLin(sceneGamma);
	vec3 rel = relFrom(vUv, depth);
	bool isSky = depth >= 0.99999;

	vec4 far = uInvProj * vec4(vUv * 2.0 - 1.0, 1.0, 1.0);
	far /= far.w;
	vec3 dir = normalize(mat3(uInvView) * far.xyz);
	vec3 eyeRel = (uInvView * vec4(0.0, 0.0, 0.0, 1.0)).xyz;
	vec3 eye = uCamFrac + eyeRel;
	vec3 P = uCamFrac + rel;
	float dist = length(rel - eyeRel);
	float jitter = ign(gl_FragCoord.xy);

	vec3 ld = lightDir();
	vec3 lc = lightColor();
	vec3 col;

	float gameFog = 0.0;
	if (!isSky && uUnderwater == 0 && uFogRange.y > uFogRange.x)
	{
		gameFog = clamp((dist - uFogRange.x) / (uFogRange.y - uFogRange.x), 0.0, 1.0);
		if (gameFog < 0.85)
			sceneLin = toLin(clamp((sceneGamma - uFogColor * gameFog) / (1.0 - gameFog), 0.0, 1.0));
	}
	float uwKeep = 1.0;
	if (!isSky && uUnderwater != 0 && uFogDensity > 0.0)
	{
		// под водой игра кладёт экспоненциальный туман: снимаем его, пока от кадра что-то осталось,
		// дальше своя толща воды
		uwKeep = exp(-uFogDensity * dist);
		if (uwKeep > 0.08)
			sceneLin = toLin(clamp((sceneGamma - uFogColor * (1.0 - uwKeep)) / uwKeep, 0.0, 1.0));
	}

	// Энд: купол вместо неба, родная текстура Энда видна поверх как фактура,
	// острова светятся рассеянным светом сверху, даль уходит в дымку цвета неба
	if (uDimension == 1)
	{
		vec3 c;
		if (isSky)
		{
			// игра рисует туннельную текстуру тёмной (~0.1), берём из неё только рисунок
			float tex = dot(sceneGamma, vec3(0.299, 0.587, 0.114));
			c = endSky(dir) * mix(1.0, clamp(tex / 0.11, 0.55, 1.5), 0.45);
		}
		else
		{
			vec3 n = axisOf(normalAt(vUv, uDepth, rel, depth, dir));
			uvec4 here = vox(ivec3(floor(P - n * 0.02)));
			uvec4 L = lut(here);
			bool solidFace = (L.a & F_OPAQUE) != 0u || ((L.a & F_CUBE) != 0u && (L.a & F_ALPHA) == 0u);
			vec3 ld = normalize(END_UP);
			float ndl = solidFace ? dot(n, ld) : 0.6;

			// мягкая тень: два луча в широком конусе, купол большой
			float vis = 1.0;
			if (ndl > 0.0 && dist < 150.0)
			{
				vec3 start = solidFace ? P + n * 0.02 : P + ld * 0.05;
				vec3 tA = normalize(cross(ld, vec3(0.0, 0.0, 1.0)));
				vec3 tB = cross(ld, tA);
				float ang = jitter * 6.2831853;
				vec3 j = (tA * cos(ang) + tB * sin(ang)) * 0.18;
				vec3 s1 = shadowTrace(start, normalize(ld + j), 120.0);
				vec3 s2 = shadowTrace(start, normalize(ld - j), 120.0);
				vis = max(max(s1.r, s1.g), s1.b) * 0.5 + max(max(s2.r, s2.g), s2.b) * 0.5;
				vis = mix(vis, 1.0, smoothstep(110.0, 150.0, dist));
			}

			// игра светит в Энде на 0.25-0.3, цвет поверхности берём из кадра с поправкой на это
			vec3 alb = min(sceneLin * 3.4, vec3(1.0));
			float up = solidFace ? n.y * 0.5 + 0.5 : 0.65;
			vec3 dome = mix(toLin(vec3(0.34, 0.31, 0.34)), toLin(vec3(0.74, 0.71, 0.77)), up);
			vec3 key = toLin(vec3(0.93, 0.91, 0.86)) * 0.55;
			c = alb * (dome * (0.7 + 0.3 * vis) + key * max(ndl, 0.0) * vis);
			if ((L.a & F_EMISSIVE) != 0u)
				c = sceneLin * 3.0;

			float haze = 1.0 - exp(-dist * 0.006);
			vec3 hazeC = endSky(dir);
			c = mix(c, hazeC, haze * 0.65);
			c = mix(c, hazeC, smoothstep(0.4, 0.85, gameFog));
		}
		outColor = vec4(c, 1.0);
		return;
	}

	// стекло на фоне неба: в кадре игры за ним её небо (с её закатным веером), меняем на своё
	if (!isSky && opaqueDepth >= 0.99999 && uUnderwater == 0)
	{
		// диск солнца игры не вычитаем, иначе за стеклом остаётся тёмный квадрат
		vec3 behind = min(toLin(texture(uOpaque, vUv).rgb), toLin(uSkyColor) * 1.3 + 0.03);
		vec3 own = atmosphere(dir) + sunDisc(dir) * (1.0 - uRain);
		sceneLin = max(sceneLin + (own - behind) * 0.65, vec3(0.0));
	}

	)"
	R"(if (isSky)
	{
		// небо всегда своё; от игры берём только то, что ярче её неба: звёзды и луну.
		// её закатный веер к этому времени уже погас
		vec3 sky = atmosphere(dir) + sunDisc(dir) * (1.0 - uRain);
		float starK = smoothstep(-0.22, -0.50, uSunDir.y);
		vec3 extra = max(sceneLin - toLin(uSkyColor) * 1.15 - 0.002, 0.0);
		// только белое: звёзды и луна, цветной веер заката не берём
		vec3 stars = vec3(min(extra.r, min(extra.g, extra.b))) * vec3(0.95, 0.97, 1.0);
		col = sky + stars * starK * (1.0 - uRain) + moonGlow(dir);
	}
	else
	{
		vec3 n = axisOf(normalAt(vUv, uDepth, rel, depth, dir));
		uvec4 here = vox(ivec3(floor(P - n * 0.02)));
		uvec4 L = lut(here);
		uvec4 front = vox(ivec3(floor(P + n * 0.3)));
		float skyLight = float(front.b >> 4u) / 15.0;
		bool water = (L.a & F_WATER) != 0u && n.y > 0.5 && opaqueDepth > depth + 1e-6;

		// растения, листва, сущности: нормаль из глубины у них скачет от кадра к кадру,
		// поэтому их тень считается без неё (иначе трава мерцает)
		bool solidFace = (L.a & (F_OPAQUE | F_WATER)) != 0u || ((L.a & F_CUBE) != 0u && (L.a & F_ALPHA) == 0u) || (L.a & F_TINT) != 0u;
		vec3 trans = vec3(0.0);
		float ndl = solidFace ? dot(n, ld) : 1.0;
		if (dist < 160.0 && ndl > 0.02 && skyLight > 0.05)
		{
			vec3 start = solidFace ? P + n * 0.02 : P + ld * 0.04 + vec3(0.0, 0.02, 0.0);
			vec3 tA = normalize(cross(ld, vec3(0.0, 1.0, 0.3)));
			vec3 tB = cross(ld, tA);
			float ang = jitter * 6.2831853;
			float rad = sqrt(hash12(gl_FragCoord.xy * 0.37 + 11.0)) * 0.022;
			vec3 j1 = (tA * cos(ang) + tB * sin(ang)) * rad;
			vec3 s1 = shadowTrace(start, normalize(ld + j1), 110.0);
			vec3 s2 = shadowTrace(start, normalize(ld - j1), 110.0);
			trans = (s1 + s2) * 0.5;
			if (abs(dot(s1 - s2, vec3(1.0))) > 0.01)
			{
				vec3 j2 = (tB * cos(ang) - tA * sin(ang)) * rad * 0.6;
				trans = (s1 + s2 + shadowTrace(start, normalize(ld + j2), 110.0) + shadowTrace(start, normalize(ld - j2), 110.0)) * 0.25;
			}
		}
		trans *= 1.0 - smoothstep(130.0, 160.0, dist);
		float vis = max(trans.r, max(trans.g, trans.b));
		if (!solidFace)
			skyLight = max(skyLight, float(here.b >> 4u) / 15.0);

		if (!water)
		{
			// игра уже осветила кадр: тёплое солнце там, где оно есть, синева в тени,
			// сквозь цветное стекло - свет его цвета
			float outside = smoothstep(0.2, 0.8, skyLight);
			vec3 shadowF = mix(vec3(1.0), toLin(vec3(0.70, 0.76, 0.92)), outside * max(dayK(), 0.4) * (1.0 - 0.6 * uRain)) * mix(1.0, 0.72, outside * dayK());
			vec3 sunF = vec3(1.0) + lc * (0.38 * smoothstep(0.0, 0.4, ndl) + 0.1) * outside;
			col = sceneLin * mix(shadowF, sunF, trans);
			if (front.r == 8u || front.r == 9u)
			{
				// под водой игра гасит небесный свет на 3 за блок, и дно у неё тёмное. здесь солнце
				// доходит сквозь толщу (красное теряется первым), волны собирают его в жилки каустики
				ivec3 fc = ivec3(floor(P + n * 0.3));
				float depthW = 0.5;
				for (int k = 1; k <= 12; k++)
				{
					uint wid = vox(fc + ivec3(0, k, 0)).r;
					if (wid != 8u && wid != 9u)
						break;
					depthW += 1.0;
				}
				vec3 att = exp(-depthW * vec3(0.30, 0.08, 0.06));
				vec3 alb = min(sceneLin * 3.0, vec3(1.0));
				float nd = solidFace ? max(dot(n, ld), 0.0) : 0.6;
				vec2 cp = vec2(uCamBlock.xz & 1023) + P.xz;
				col += alb * lc * att * vis * nd * (0.5 + caustic(cp) * 0.6);
				col += alb * atmosphere(vec3(0.0, 1.0, 0.0)) * att * 0.3 * smoothstep(0.0, 0.3, skyLight + float(here.b >> 4u) / 15.0);
			}
			if (uUnderwater != 0 && (here.r == 8u || here.r == 9u) && n.y < -0.5)
			{
				// поверхность снизу: в круге над головой небо сквозь воду, дальше полное отражение толщи
				vec3 wn = waveNormal(vec2(uCamBlock.xz & 1023) + P.xz, 0.6);
				vec3 rr = refract(dir, -wn, 1.33);
				vec3 deep = toLin(vec3(0.05, 0.20, 0.27)) * (atmosphere(vec3(0.0, 1.0, 0.0)) * 0.7 + lc * 0.4);
				if (dot(rr, rr) < 1e-4)
					col = deep;
				else
				{
					vec3 sky = atmosphere(rr) * mix(0.3, 1.0, skyLight) + lc * pow(max(dot(rr, ld), 0.0), 60.0) * 2.0;
					float edge = smoothstep(0.0, 0.25, rr.y);
					col = mix(deep, sky * toLin(vec3(0.75, 0.95, 1.0)), edge);
				}
			}

			// свет блоков (факелы, лава, светокамень) тёплый; сами источники светятся
			vec2 sl = smoothLight(P + n * 0.5);
			float blk = sl.x;
			// днём на улице цвет факела слабее, но не пропадает; ночью и в пещерах - в полную силу
			float torch = pow(blk, 1.3) * (1.0 - 0.65 * sl.y * dayK());
			if (torch > 0.02 && dist < 64.0)
			{
				vec3 lcol = blockLightColor(P + n * 0.5);
				col *= mix(vec3(1.0), lcol, torch * 0.9);
				// свечение у источника: свой свет поверх тёмной ночи, в цвет поверхности
				float night = 1.0 - 0.6 * sl.y * dayK();
				vec3 hue = sceneLin / max(max(sceneLin.r, max(sceneLin.g, sceneLin.b)), 0.04);
				hue = mix(vec3(0.5), hue, 0.6);
				col += hue * vec3(0.55, 0.30, 0.10) * min(gGlowWarm, 1.0) * 0.6 * night;
				// красный факел светит на 7 из 15: свечение у него слабое, только намёк на цвет
				col += hue * vec3(0.70, 0.07, 0.04) * min(gGlowRed, 1.0) * 0.18 * night;
			}
			if (here.r == 76u)
				col += sceneLin * vec3(0.9, 0.18, 0.14) * smoothstep(0.25, 0.7, sceneLin.r);
			if ((L.a & F_EMISSIVE) != 0u)
				col *= 2.4;
			if (here.r == 50u || here.r == 51u)
				col += sceneLin * smoothstep(0.3, 0.75, dot(sceneLin, vec3(0.333))) * 3.5;

			// блестящие блоки: железо, золото, алмаз, изумруд, стекло, чуть-чуть бетон
			uint id = here.r;
			// f0 - отражение в лоб, cap - предел вскользь (шероховатость): у матового почти нет
			float f0 = 0.0, cap = 0.0;
			if (id == 42u) { f0 = 0.25; cap = 0.45; }
			else if (id == 41u) { f0 = 0.3; cap = 0.5; }
			else if (id == 57u) { f0 = 0.05; cap = 0.2; }
			else if (id == 241u || id == 20u) { f0 = 0.04; cap = 0.2; }
			if (id == 251u)
			{
				// бетон матовый: только мягкий блик солнца
				vec3 r = reflect(dir, n);
				col += lc * pow(max(dot(r, ld), 0.0), 60.0) * 0.06 * vis;
			}
			if (f0 > 0.0 && dist < 72.0)
			{
				bool metal = id == 41u || id == 42u;
				vec3 r = reflect(dir, n);
				vec3 refl = atmosphere(r) * mix(0.15, 1.0, skyLight);
				Hit rh = trace(P + n * 0.02, r, 48.0, 96);
				if (rh.hit)
					refl = shadeHit(rh, P + n * 0.02, r);
				vec4 ssr = screenReflect(rel + n * 0.03, r, eyeRel);
				refl = mix(refl, ssr.rgb, ssr.a);
				if (metal)
					refl *= sceneLin / max(max(sceneLin.r, sceneLin.g), max(sceneLin.b, 0.05)) * 0.9;
				float fres = f0 + (1.0 - f0) * pow(1.0 - clamp(dot(-dir, n), 0.0, 1.0), 5.0);
				col = mix(col, refl, min(fres, cap));
				float sp = max(dot(r, ld), 0.0);
				col += lc * pow(sp, metal ? 120.0 : 400.0) * (metal ? 2.0 : 3.0) * vis;
			}
		}
		else
		{
			// вода: дно сквозь толщу, преломление, отражения, блики
			vec3 bottomRel = relFrom(vUv, opaqueDepth);
			float thick = max(length(bottomRel - eyeRel) - dist, 0.0);
			vec2 wp = vec2(uCamBlock.xz & 1023) + P.xz;
			vec3 wn = waveNormal(wp, 0.9);

			vec2 ruv = vUv + wn.xz * 0.025 * min(thick, 3.0) / max(dist * 0.15, 1.0);
			float rd = texture(uOpaqueDepth, ruv).r;
			if (rd < depth)
				ruv = vUv;
			vec3 bottom = toLin(texture(uOpaque, ruv).rgb);
			float thickR = max(length(relFrom(ruv, texture(uOpaqueDepth, ruv).r) - eyeRel) - dist, 0.0);
			vec3 absorb = exp(-thickR * vec3(0.38, 0.11, 0.08));
			vec3 scatter = toLin(vec3(0.10, 0.36, 0.42)) * (1.0 - exp(-thickR * 0.3)) * (atmosphere(vec3(0.0, 1.0, 0.0)) * 0.6 + lc * 0.4) * (0.3 + 0.7 * skyLight);
			vec3 under = bottom * absorb + scatter;

			vec3 r = reflect(dir, wn);
			r.y = abs(r.y) + 0.01;
			r = normalize(r);
			vec3 refl = atmosphere(r) * mix(0.15, 1.0, skyLight);
			vec4 cl = clouds(P, r, 1e6, 0.5);
			refl = refl * cl.a + cl.rgb * skyLight;
			Hit rh = trace(P + vec3(0.0, 0.05, 0.0), r, 80.0, 140);
			if (rh.hit)
				refl = shadeHit(rh, P + vec3(0.0, 0.05, 0.0), r);
			vec4 ssr = screenReflect(rel + vec3(0.0, 0.05, 0.0), r, eyeRel);
			refl = mix(refl, ssr.rgb, ssr.a);

			float cosv = clamp(dot(-dir, wn), 0.0, 1.0);
			float fres = 0.02 + 0.98 * pow(1.0 - cosv, 5.0);
			col = mix(under, refl, clamp(fres, 0.0, 0.75));
			float s = max(dot(r, ld), 0.0);
			col += lc * (pow(s, 900.0) * 60.0 + pow(s, 120.0) * 1.2) * vis * skyLight;
		}

		if (uRain > 0.01 && !water && n.y > 0.5 && skyLight > 0.85 && solidFace && dist < 90.0)
		{
			vec2 wxz = vec2(uCamBlock.xz & 1023) + P.xz;
			float puddle = smoothstep(0.50, 0.60, texture(uNoise, vec3(wxz * (46.0 / 1024.0), 0.2)).r) * uRain;
			vec3 wn = waveNormal(wxz * 2.0, 0.12 + 0.35 * puddle);
			vec3 r = reflect(dir, wn);
			r.y = abs(r.y) + 0.01;
			r = normalize(r);
			vec3 refl = atmosphere(r);
			vec4 ssr = screenReflect(rel + vec3(0.0, 0.03, 0.0), r, eyeRel);
			refl = mix(refl, ssr.rgb, ssr.a);
			float cosv = clamp(dot(-dir, wn), 0.0, 1.0);
			float fres = mix(0.03, 0.10, puddle) + 0.9 * pow(1.0 - cosv, 5.0);
			col *= mix(1.0, 0.62, uRain);
			col = mix(col, refl, clamp(fres, 0.0, mix(0.4, 0.85, puddle)) * uRain);
		}

		// дымка: тёплая к солнцу
		if (uUnderwater == 0)
		{
		float haze = 1.0 - exp(-dist * mix(0.0022, 0.012, uRain));
		vec3 airCol = atmosphere(normalize(vec3(dir.x, max(dir.y, 0.02), dir.z)));
		col = mix(col, airCol * 0.95, haze * mix(0.42, 0.7, uRain));
		// у края прорисовки мир уходит в небо, а не в белую стену тумана
		col = mix(col, airCol, smoothstep(0.4, 0.85, gameFog));
		}
	}

	if (uUnderwater == 0)
	{
		vec4 cl = clouds(eye, dir, isSky ? 1e6 : dist, jitter);
		col = col * cl.a + cl.rgb;

		// лучи солнца сквозь листву и кромки: по экрану к солнцу
		vec4 sc = uViewProj * vec4(uSunDir * 1000.0, 1.0);
		if (sc.w > 0.0 && uSunDir.y > -0.08)
		{
			vec2 sunUv = sc.xy / sc.w * 0.5 + 0.5;
			const int RAY_STEPS = 48;
			vec2 delta = (vUv - sunUv) / float(RAY_STEPS);
			vec2 uv = vUv - delta * jitter;
			float illum = 0.0;
			float decay = 1.0;
			for (int i = 0; i < RAY_STEPS; i++)
			{
				uv -= delta;
				if (uv.x < 0.0 || uv.y < 0.0 || uv.x > 1.0 || uv.y > 1.0)
					break;
				illum += (texture(uDepth, uv).r >= 0.99999 ? 1.0 : 0.0) * decay;
				decay *= 0.96;
			}
			illum /= float(RAY_STEPS);
			float facing = pow(max(dot(dir, uSunDir), 0.0), 3.0);
			float shafts = illum * (1.0 - illum) * 4.0;
			if (isSky)
				shafts *= 0.35;
			col += sunLight() * shafts * facing * (0.35 + 0.9 * sunsetK()) * (1.0 - uRain);
		}
	}
	else
	{
		// под водой: красный гаснет первым, дальше всё уходит в мутную сине-зелёную толщу
		float day = max(dayK(), 0.08);
		vec3 deepC = toLin(vec3(0.06, 0.24, 0.32)) * (atmosphere(vec3(0.0, 1.0, 0.0)) * 0.7 + lc * 0.5 + 0.02);
		float d = isSky ? 60.0 : dist;
		vec3 absorb = exp(-d * vec3(0.26, 0.075, 0.06));
		float murk = 1.0 - exp(-d * 0.085);
		if (isSky)
			col = deepC * 1.6;
		else
			col = col * absorb + deepC * murk;

		// лучи солнца в толще: точки вдоль взгляда, освещённые солнцем сквозь воду
		if (dayK() > 0.05)
		{
			float len = min(d, 24.0);
			float shaft = 0.0;
			const int SH = 6;
			for (int i = 0; i < SH; i++)
			{
				float t = (float(i) + jitter) / float(SH) * len;
				vec3 q = eye + dir * t;
				uvec4 v = vox(ivec3(floor(q)));
				if (v.r != 8u && v.r != 9u)
					continue;
				vec3 s = shadowTrace(q, ld, 40.0);
				float wob = 0.6 + 0.4 * waveHeight((vec2(uCamBlock.xz & 1023) + q.xz) * 0.9 + vec2(uTime * 0.2));
				shaft += max(s.r, max(s.g, s.b)) * wob * exp(-t * 0.09);
			}
			shaft /= float(SH);
			float facing = 0.35 + 0.65 * pow(max(dot(dir, ld), 0.0), 4.0);
			col += lc * toLin(vec3(0.55, 0.85, 0.9)) * shaft * facing * 0.12 * (1.0 - uRain * 0.6);
		}
	}

	outColor = vec4(col, 1.0);
}
)";

	static const char *TERRAIN_VERTEX = R"(#version 120
uniform mat4 uInvView;
uniform vec3 uCamPos;
uniform float uTime;
varying vec2 vUv;
varying float vFog;

bool isPlant(float i)
{
	return i == 39.0 || i == 56.0 || i == 12.0 || i == 13.0 || i == 15.0 || i == 63.0 || i == 79.0 || (i >= 88.0 && i <= 95.0);
}

bool isLeaf(float i)
{
	return i == 52.0 || i == 53.0 || i == 132.0 || i == 133.0 || i == 196.0 || i == 197.0 || i == 143.0;
}

void main()
{
	vec4 v = gl_Vertex;
	vec2 uv = gl_MultiTexCoord0.xy;
	vec2 cell = uv * 16.0 + 0.0003;
	vec2 tile = floor(cell);
	float idx = tile.x + tile.y * 16.0;
	bool plant = isPlant(idx);
	bool leaf = isLeaf(idx);
	if (plant || leaf)
	{
		vec3 w = (uInvView * (gl_ModelViewMatrix * v)).xyz + uCamPos;
		float ph = uTime * 1.7 + w.x * 1.1 + w.z * 0.9;
		if (plant)
		{
			// качается верх, корень стоит
			float top = step(fract(cell.y), 0.5);
			v.x += sin(ph) * 0.09 * top;
			v.z += cos(ph * 0.83 + 1.3) * 0.07 * top;
		}
		else
		{
			ph += w.y * 1.3;
			v.x += sin(ph * 0.9) * 0.035;
			v.y += sin(ph * 1.2 + 0.7) * 0.025;
			v.z += cos(ph) * 0.035;
		}
	}
	vec4 vp = gl_ModelViewMatrix * v;
	vFog = length(vp.xyz);
	// атлас 256x512: v сжимает матрица текстуры
	vUv = (gl_TextureMatrix[0] * vec4(uv, 0.0, 1.0)).xy;
	gl_FrontColor = gl_Color;
	gl_Position = gl_ProjectionMatrix * vp;
}
)";

	static const char *TERRAIN_FRAGMENT = R"(#version 120
uniform sampler2D uTex;
uniform int uFogMode;
varying vec2 vUv;
varying float vFog;

void main()
{
	vec4 c = texture2D(uTex, vUv) * gl_Color;
	float f = 1.0;
	if (uFogMode == 1)
		f = clamp((gl_Fog.end - vFog) * gl_Fog.scale, 0.0, 1.0);
	else if (uFogMode == 2)
		f = clamp(exp(-gl_Fog.density * vFog), 0.0, 1.0);
	gl_FragColor = vec4(mix(gl_Fog.color.rgb, c.rgb, f), c.a);
}
)";

	static const char *FINAL = R"(#version 330 core
in vec2 vUv;
out vec4 outColor;
uniform sampler2D uHdr;
uniform float uExposure;

vec3 aces(vec3 x)
{
	return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}

void main()
{
	vec3 hdr = texture(uHdr, vUv).rgb;
	// свечение: только то, что ярче белого (солнце, блики), плюс лёгкая общая дымка света
	vec3 bloom = vec3(0.0);
	float w = 0.0;
	for (int l = 2; l <= 7; l++)
	{
		float k = 1.0 / float(l);
		bloom += textureLod(uHdr, vUv, float(l)).rgb * k;
		w += k;
	}
	bloom /= w;
	vec3 bright = max(bloom - vec3(0.9), 0.0);
	vec3 c = hdr + bright * 0.55 + bloom * 0.05;

	c = aces(c * uExposure);
	c = pow(c, vec3(1.0 / 2.2));
	c = mix(c, c * c * (3.0 - 2.0 * c), 0.08);
	float lum = dot(c, vec3(0.299, 0.587, 0.114));
	c = mix(vec3(lum), c, 0.96);
	c = mix(c, c * vec3(1.02, 1.0, 0.98), 0.4);
	vec2 v = vUv - 0.5;
	c *= 1.0 - dot(v, v) * 0.35;
	outColor = vec4(clamp(c, 0.0, 1.0), 1.0);
}
)";
}
