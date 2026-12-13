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

	// общая часть: функции мира, неба, лучей. к ней приклеивается MAIN (кадр) или GI_MAIN
	// (непрямой свет) - glShaderSource с двумя строками
	static const char *COMMON = R"(#version 330 core
in vec2 vUv;
layout(location = 0) out vec4 outColor;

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
// мокрость поверхностей: растёт под дождём, после него медленно спадает
uniform float uWet;
// мобы и игроки для теней: центр и полуоси эллипсоида от блока камеры
uniform vec4 uEntC[32];
uniform vec4 uEntR[32];
uniform int uEntCount;
// карта теней сущностей (настоящие модели со стороны солнца), 0 - нет
uniform sampler2DShadow uEntShadow;
uniform int uEntShadowOn;
uniform mat4 uEntShadowMat;
uniform float uTime;
uniform int uUnderwater;
uniform vec2 uTexel;
uniform int uFrame;
uniform int uDimension;
// цвет поверхности без света (пишет шейдер чанков): rgb - текстура с подкраской травы, a - расстояние
uniform sampler2D uAlbedo;
// небо из SKY_MAIN: равнопромежуточная карта, см. skyUv
uniform sampler2D uSkyLut;
uniform sampler2D uTransLut;
uniform sampler2D uMsLut;
// непрямой свет в половинном разрешении: rgb - свет, a - сколько кадров накоплено;
// uGeom: x - расстояние, yzw - нормаль, по ним размытие не перетекает через края
uniform sampler2D uGi;
uniform sampler2D uGeom;
// кэш непрямого света для попаданий лучей (много отскоков): GI-буфер с его камерой
uniform sampler2D uBounceGi;
uniform sampler2D uBounceGeom;
uniform mat4 uBounceViewProj;
uniform vec3 uBounceOffset;
uniform int uBounceOk;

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
const float CLOUD_BOTTOM = 420.0;
const float CLOUD_TOP = 700.0;
// ослабление света в облаке на блок при плотности 1
const float CLOUD_SIGMA = 0.05;

vec3 toLin(vec3 c) { return pow(max(c, 0.0), vec3(2.2)); }

// ---------------------------------------------------------------- время суток

float sunUp() { return uSunDir.y; }
float dayK() { return smoothstep(-0.16, 0.30, uSunDir.y); }
// закат короткий: только пока солнце у самого горизонта
float sunsetK() { return (1.0 - smoothstep(0.0, 0.28, uSunDir.y)) * smoothstep(-0.20, -0.02, uSunDir.y); }
// золотой час: солнце невысоко, свет тёплый и косой. держится дольше, чем по физике
float goldK() { return smoothstep(-0.06, 0.03, uSunDir.y) * (1.0 - smoothstep(0.06, 0.45, uSunDir.y)); }
// синий час: солнце только что ушло, небо глубоко-синее с розовым краем
float blueK() { return smoothstep(-0.32, -0.12, uSunDir.y) * (1.0 - smoothstep(-0.05, 0.05, uSunDir.y)); }
float nightK() { return 1.0 - smoothstep(-0.30, -0.10, uSunDir.y); }
float lumOf(vec3 c) { return dot(c, vec3(0.2126, 0.7152, 0.0722)); }
// перекрасить в цвет hue, яркость оставить
vec3 tintLum(vec3 c, vec3 hue, float a) { return mix(c, hue * (lumOf(c) / lumOf(hue)), clamp(a, 0.0, 1.0)); }

// ---------------------------------------------------------------- атмосфера (Хиллер 2020)
// километры, центр планеты под камерой. три карты: пропускание (TRANS_MAIN), многократное
// рассеяние (MS_MAIN) - считаются один раз; небо вокруг камеры (SKY_MAIN) - каждый кадр.
const float PI = 3.14159265359;
const float Rg = 6360.0;
const float Rt = 6460.0;
// солнце в единицах кадра: освещённость перпендикулярной площадки, рассеянная часть блока
// считается без деления на pi, поэтому небо интегрируется с SUN_I * pi
const float SUN_I = 1.55;
const float MOON_K = 0.022;

float raySphere(vec3 ro, vec3 rd, float R)
{
	float b = dot(ro, rd);
	float c = dot(ro, ro) - R * R;
	float disc = b * b - c;
	if (disc < 0.0)
		return -1.0;
	float s = sqrt(disc);
	float t0 = -b - s, t1 = -b + s;
	if (t0 > 0.0)
		return t0;
	if (t1 > 0.0)
		return t1;
	return -1.0;
}

void sampleMedium(float h, out vec3 rayleighS, out float mieS, out vec3 ext)
{
	float rD = exp(-h / 8.0);
	// в дождь воздух мутнее
	float mD = exp(-h / 1.2) * (1.0 + 2.5 * uRain);
	float oD = max(0.0, 1.0 - abs(h - 25.0) / 15.0);
	rayleighS = vec3(5.802, 13.558, 33.1) * 1e-3 * rD;
	mieS = 3.996e-3 * mD;
	float mieA = 4.40e-3 * mD;
	vec3 ozoneA = vec3(0.650, 1.881, 0.085) * 1e-3 * oD;
	ext = rayleighS + vec3(mieS + mieA) + ozoneA;
}

float rayleighPhase(float c) { return 3.0 / (16.0 * PI) * (1.0 + c * c); }
float miePhase(float c)
{
	const float g = 0.8;
	float k = 3.0 / (8.0 * PI) * (1.0 - g * g) / (2.0 + g * g);
	return k * (1.0 + c * c) / pow(1.0 + g * g - 2.0 * g * c, 1.5);
}

vec2 transmittanceUV(float r, float mu)
{
	float H = sqrt(Rt * Rt - Rg * Rg);
	float rho = sqrt(max(0.0, r * r - Rg * Rg));
	float disc = r * r * (mu * mu - 1.0) + Rt * Rt;
	float d = max(0.0, -r * mu + sqrt(max(disc, 0.0)));
	float dMin = Rt - r, dMax = rho + H;
	return vec2((d - dMin) / (dMax - dMin), rho / H);
}
vec3 transmittance(float r, float mu) { return textureLod(uTransLut, transmittanceUV(r, mu), 0.0).rgb; }

float planetShadow(vec3 P, vec3 L)
{
	float r = length(P);
	float mu = dot(P / r, L);
	float muH = -sqrt(max(0.0, 1.0 - (Rg / r) * (Rg / r)));
	return smoothstep(muH - 0.004, muH + 0.004, mu);
}

vec3 multiScatter(float r, float muS)
{
	vec2 uv = vec2(muS * 0.5 + 0.5, (r - Rg) / (Rt - Rg));
	uv = clamp(uv, vec2(0.5 / 32.0), vec2(1.0 - 0.5 / 32.0));
	return textureLod(uMsLut, uv, 0.0).rgb;
}

// высота камеры: уровень моря игры 63
float cameraRadius() { return Rg + max((float(uCamBlock.y) - 63.0) * 0.001, 0.0) + 0.002; }

// источник неба: солнце днём, луна ночью (в обратной стороне, много слабее)
float moonness() { return (1.0 - smoothstep(-0.12, -0.02, uSunDir.y)); }
vec3 keyDir() { return moonness() > 0.5 ? -uSunDir : uSunDir; }
float keyIllum() { return SUN_I * PI * (moonness() > 0.5 ? MOON_K : 1.0); }

// одиночное и многократное рассеяние вдоль луча внутри атмосферы
void integrateAtmo(vec3 P, vec3 D, vec3 sunD, float illum, int steps, out vec3 L, out vec3 T)
{
	L = vec3(0.0);
	T = vec3(1.0);
	float tTop = raySphere(P, D, Rt);
	float tGround = raySphere(P, D, Rg);
	float tEnd = tTop < 0.0 ? 0.0 : tTop;
	if (tGround > 0.0)
		tEnd = min(tEnd, tGround);
	if (tEnd <= 0.0)
		return;
	float c = dot(D, sunD);
	float phR = rayleighPhase(c), phM = miePhase(c);
	float tPrev = 0.0;
	for (int i = 0; i < steps; ++i)
	{
		float f = float(i + 1) / float(steps);
		float tNew = tEnd * f * f;
		float dt = tNew - tPrev;
		float t = tPrev + 0.3 * dt;
		tPrev = tNew;
		vec3 p = P + D * t;
		float r = length(p);
		float muS = dot(p / r, sunD);
		vec3 rs, ext;
		float ms;
		sampleMedium(r - Rg, rs, ms, ext);
		vec3 sunT = transmittance(r, muS) * planetShadow(p, sunD);
		vec3 S = illum * (sunT * (rs * phR + ms * phM) + multiScatter(r, muS) * (rs + ms));
		vec3 st = exp(-ext * dt);
		L += T * (S - S * st) / max(ext, vec3(1e-7));
		T *= st;
	}
}

// пропускание воздуха до солнца у камеры
vec3 sunTransmit() { return transmittance(cameraRadius(), uSunDir.y) * planetShadow(vec3(0.0, cameraRadius(), 0.0), uSunDir); }

vec3 sunLight()
{
	// днём свет чуть тёплый, в золотой час - густо-оранжевый; у самого горизонта не гаснет
	// резко: воздух ещё подсвечен, свет держится до ухода диска
	vec3 s = sunTransmit();
	s = tintLum(s, vec3(1.0, 0.93, 0.84), 0.35 * (1.0 - goldK()));
	s = tintLum(s, vec3(1.0, 0.58, 0.28), goldK() * 0.55);
	s *= 1.0 + 0.6 * goldK() * (1.0 - smoothstep(0.0, 0.25, uSunDir.y));
	return s * (1.0 - 0.85 * uRain);
}

vec3 moonLight()
{
	// лунный свет: тот же путь сквозь воздух, глаз ночью видит его синеватым
	vec3 T = transmittance(cameraRadius(), -uSunDir.y);
	float l = dot(T, vec3(0.2126, 0.7152, 0.0722));
	return vec3(l) * vec3(0.62, 0.74, 1.0) * MOON_K * 1.6 * smoothstep(0.0, 0.12, -uSunDir.y) * (1.0 - 0.7 * uRain);
}

vec3 lightDir() { return uSunDir.y >= -0.02 ? uSunDir : -uSunDir; }
vec3 lightColor() { return uSunDir.y >= -0.02 ? sunLight() : moonLight(); }
float lightI() { return SUN_I; }

// небо вокруг камеры из карты: широта плотнее у горизонта, долгота от солнца (как в PTEngine)
vec3 skyMap(vec3 d)
{
	float rCam = cameraRadius();
	float vHorizon = sqrt(rCam * rCam - Rg * Rg);
	float beta = acos(clamp(vHorizon / rCam, -1.0, 1.0));
	float zha = PI - beta;
	float vza = acos(clamp(d.y, -1.0, 1.0));
	float v;
	if (vza < zha)
	{
		float c = vza / zha;
		v = (1.0 - sqrt(max(1.0 - c, 0.0))) * 0.5;
	}
	else
	{
		float c = (vza - zha) / beta;
		v = 0.5 + 0.5 * sqrt(clamp(c, 0.0, 1.0));
	}
	vec2 dh = d.xz, sh = uSunDir.xz;
	float ldh = length(dh), lsh = length(sh);
	float cphi = (ldh > 1e-5 && lsh > 1e-5) ? dot(dh, sh) / (ldh * lsh) : 1.0;
	float u = sqrt(acos(clamp(cphi, -1.0, 1.0)) / PI);
	vec2 ts = vec2(textureSize(uSkyLut, 0));
	vec2 uv = clamp(vec2(u, v), 0.5 / ts, 1.0 - 0.5 / ts);
	return textureLod(uSkyLut, uv, 0.0).rgb;
}

// небо по направлению: карта, ореол у солнца (резкий, мимо карты), погода
vec3 atmosphere(vec3 d)
{
	// под горизонтом карта даёт землю планеты - здесь вместо неё приглушённый горизонт
	vec3 dd = d.y < 0.0 ? normalize(vec3(d.x, 0.0, d.z)) : d;
	vec3 sky = skyMap(dd);
	float cs = dot(dd, uSunDir);
	if (cs > 0.9)
	{
		float g = 0.97, g2 = g * g;
		float ph = (1.0 - g2) / (4.0 * PI * pow(max(1.0 + g2 - 2.0 * g * cs, 1e-5), 1.5));
		vec3 T = transmittance(cameraRadius(), max(dd.y, 0.0));
		sky += SUN_I * PI * T * ph * 0.0025 * smoothstep(0.9, 0.99, cs) * (1.0 - uRain) * vec3(1.0, 0.93, 0.82);
	}
	// краски по времени суток поверх физики (как в паках шейдеров): у горизонта к солнцу
	// оранжевое, в стороне розоватое, зенит в синий час уходит в густую синеву
	{
		float up = max(dd.y, 0.0);
		float hor = exp(-up * 5.0);
		vec2 sh = uSunDir.xz;
		float toSun = length(sh) > 1e-4 ? clamp(dot(normalize(dd.xz + 1e-5), normalize(sh)) * 0.5 + 0.5, 0.0, 1.0) : 0.5;
		vec3 warm = mix(vec3(0.95, 0.52, 0.62), vec3(1.0, 0.56, 0.24), toSun * toSun);
		float g = goldK();
		sky = tintLum(sky, warm, g * hor * (0.35 + 0.45 * toSun));
		sky *= 1.0 + g * hor * toSun * 0.5;
		// днём зенит насыщеннее, горизонт светлее и белее
		float day = dayK() * (1.0 - g);
)"
	R"(		sky = tintLum(sky, vec3(0.30, 0.52, 1.0), day * smoothstep(0.1, 0.7, up) * 0.35);
		sky = mix(sky, vec3(lumOf(sky)) * vec3(0.92, 0.97, 1.05), day * hor * 0.22);
		// синий час: физика гасит небо быстро и в серое, здесь оно держится синим с розовым краем
		float b = blueK();
		vec3 blueSky = mix(vec3(0.20, 0.30, 0.75), vec3(0.42, 0.30, 0.62), hor);
		float glowSide = hor * pow(toSun, 1.5) * smoothstep(-0.22, -0.02, uSunDir.y);
		blueSky = mix(blueSky, vec3(1.0, 0.48, 0.32), glowSide);
		sky = tintLum(sky, blueSky, b * (0.75 - 0.25 * glowSide));
		sky += blueSky * 0.010 * b * (0.4 + 0.6 * hor);
		// ночь: тёмно-синий купол, к горизонту светлее
		float nk = nightK();
		sky += mix(vec3(0.050, 0.075, 0.16), vec3(0.075, 0.095, 0.15), hor) * 0.022 * nk;
	}
	// свечение ночного неба: совсем чёрным не бывает
	sky += vec3(0.55, 0.7, 0.9) * 0.0012 * (0.3 + 0.7 * exp(-max(dd.y, 0.0) * 4.0));
	// пасмурно: ровная серая пелена
	float lum = dot(sky, vec3(0.2126, 0.7152, 0.0722));
	sky = mix(sky, vec3(lum) * mix(0.75, 1.0, dd.y), uRain * 0.85);
	if (d.y < 0.0)
		sky *= mix(1.0, 0.45, (1.0 - smoothstep(-0.35, 0.0, d.y)));
	return sky;
}

// диск солнца: угловой радиус ~0.27 градуса, к краю темнее
const float SUN_COS = 0.99989;
vec3 sunDisc(vec3 d)
{
	float c = dot(d, uSunDir);
	float soft = smoothstep(SUN_COS - 0.000006, SUN_COS + 0.000002, c);
	if (soft <= 0.0)
		return vec3(0.0);
	float x = clamp((1.0 - c) / (1.0 - SUN_COS), 0.0, 1.0);
	float limb = 1.0 - 0.6 * (1.0 - sqrt(max(0.0, 1.0 - x)));
	float solid = 2.0 * PI * (1.0 - SUN_COS);
	// яркость диска ограничена: настоящая в сотни тысяч раз выше белого, в кадре это только засветка
	return min(sunTransmit() * SUN_I * PI / solid, vec3(400.0)) * limb * soft * (1.0 - uRain);
}

// своя луна вместо квадрата игры: диск ~1 градус, моря из шума, край темнее, ореол
vec3 moonDisc(vec3 d)
{
	vec3 md = -uSunDir;
	float c = dot(d, md);
	const float MOON_COS = 0.99945;
	if (c < MOON_COS - 0.00002)
		return vec3(0.0);
	float night = smoothstep(-0.05, 0.15, md.y) * (1.0 - uRain);
	vec3 tA = normalize(cross(md, vec3(0.0, 0.0, 1.0)));
	vec3 tB = cross(md, tA);
	float rad = sqrt(max(1.0 - MOON_COS * MOON_COS, 1e-8));
	vec2 q = vec2(dot(d, tA), dot(d, tB)) / rad;
	float r2 = dot(q, q);
	float edge = 1.0 - smoothstep(0.92, 1.0, sqrt(r2));
	float z = sqrt(max(1.0 - r2, 0.0));
	float maria = texture(uNoise, vec3(q * 0.35 + 0.5, 0.31)).r * 0.6 + texture(uNoise, vec3(q * 0.9 + 0.2, 0.77)).r * 0.4;
	float alb = mix(0.62, 1.0, smoothstep(0.38, 0.62, maria));
	float limb = 0.55 + 0.45 * z;
	return vec3(0.92, 0.95, 1.0) * 0.11 * alb * limb * edge * night;
}

float hash13(vec3 p3)
{
	p3 = fract(p3 * 0.1031);
	p3 += dot(p3, p3.zyx + 31.32);
	return fract((p3.x + p3.y) * p3.z);
}

// звёзды: точки по сетке направлений, яркость по степенному закону, цвет от голубого до тёплого
vec3 starField(vec3 d)
{
	vec3 sum = vec3(0.0);
	for (int layer = 0; layer < 2; layer++)
	{
		float sc = layer == 0 ? 160.0 : 290.0;
		vec3 p = d * sc + float(layer) * 37.0;
		vec3 c = floor(p);
		vec3 f = fract(p);
		float h = hash13(c);
		float th = layer == 0 ? 0.985 : 0.975;
		if (h < th)
			continue;
		vec3 sp = vec3(hash13(c + 1.3), hash13(c + 5.1), hash13(c + 9.7)) * 0.6 + 0.2;
		vec3 q = f - sp;
		q -= d * dot(q, d);
		float b = pow((h - th) / (1.0 - th), 4.0) * (layer == 0 ? 1.0 : 0.35);
		float tw = 0.75 + 0.25 * sin(uTime * (2.0 + 3.0 * h) + h * 91.0);
		float t = hash13(c + 3.3);
		vec3 tint = t < 0.3 ? vec3(0.75, 0.85, 1.0) : (t > 0.85 ? vec3(1.0, 0.85, 0.65) : vec3(1.0));
		sum += tint * b * tw * exp(-dot(q, q) * 45.0);
	}
	return sum * 2.2;
}

// корона у солнца: тёплое свечение вплотную к диску (в глазу и в объективе)
vec3 sunGlow(vec3 d)
{
	float c = max(dot(d, uSunDir), 0.0);
	vec3 T = sunTransmit();
	return T * vec3(1.0, 0.88, 0.70) * (pow(c, 4000.0) * 2.5 + pow(c, 600.0) * 0.25 + pow(c, 60.0) * 0.03) * (1.0 - uRain) * smoothstep(-0.05, 0.02, uSunDir.y);
}

vec3 moonGlow(vec3 d)
{
	float night = smoothstep(0.0, 0.2, -uSunDir.y) * (1.0 - uRain);
	float m = max(dot(d, -uSunDir), 0.0);
	// сам диск луны рисует игра, здесь только ореол вокруг
	return vec3(0.55, 0.65, 0.9) * (pow(m, 400.0) * 0.012 + pow(m, 40.0) * 0.002) * night;
}

const vec3 GLASS_COLORS[16] = vec3[16](
	vec3(0.98, 1.0, 1.0), vec3(0.98, 0.5, 0.11), vec3(0.78, 0.31, 0.74), vec3(0.23, 0.70, 0.85),
	vec3(1.0, 0.85, 0.24), vec3(0.50, 0.78, 0.12), vec3(0.95, 0.55, 0.67), vec3(0.28, 0.31, 0.32),
	vec3(0.62, 0.62, 0.59), vec3(0.09, 0.61, 0.61), vec3(0.54, 0.20, 0.72), vec3(0.24, 0.27, 0.67),
	vec3(0.51, 0.33, 0.20), vec3(0.37, 0.49, 0.09), vec3(0.69, 0.18, 0.15), vec3(0.11, 0.11, 0.13));

// ---------------------------------------------------------------- мир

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

// сколько света солнца доходит по лучу: 0 - тень, цвет - сквозь цветное стекло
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

// тень от мобов и игроков: луч к солнцу против эллипсоидов. полутень растёт с расстоянием
// до заслона (солнце не точка); точку внутри эллипсоида (сам моб) не затеняем
float entityShadow(vec3 ro, vec3 rd)
{
	float vis = 1.0;
	for (int i = 0; i < 32; i++)
	{
		if (i >= uEntCount)
			break;
		vec3 r = uEntR[i].xyz;
		vec3 o = (ro - uEntC[i].xyz) / r;
		float oo = dot(o, o);
		if (oo < 1.05 || oo > 2500.0)
			continue;
		vec3 d = rd / r;
		float dd = dot(d, d);
		float t = -dot(o, d) / dd;
		if (t <= 0.0)
			continue;
		vec3 q = o + d * t;
		float m = length(q);
		float soft = clamp((0.03 + t * 0.012) / min(r.x, min(r.y, r.z)), 0.06, 0.7);
		vis *= mix(0.0, 1.0, smoothstep(1.0 - soft, 1.0 + soft * 0.5, m));
	}
	return vis;
}

// тень от моделей сущностей по карте теней: -1, если точка вне карты.
// солнце почти точка: тень от человека резкая, край размыт на пару сантиметров
float entityShadowMap(vec3 p, float jit)
{
	vec4 s = uEntShadowMat * vec4(p - uCamFrac, 1.0);
	if (max(abs(s.x), abs(s.y)) > 0.985 || abs(s.z) > 0.995)
		return -1.0;
	vec3 c = s.xyz * 0.5 + 0.5;
	c.z -= 0.00012;
	float tx = 1.0 / 2048.0;
	float a = jit * 6.2831853;
	mat2 rot = mat2(cos(a), sin(a), -sin(a), cos(a));
	const vec2 k[8] = vec2[8](vec2(-0.613, 0.617), vec2(0.170, -0.040), vec2(-0.299, 0.791), vec2(0.645, 0.493),
		vec2(-0.651, -0.717), vec2(0.421, 0.027), vec2(-0.817, -0.271), vec2(-0.705, 0.033));
	float v = 0.0;
	for (int i = 0; i < 8; i++)
		v += texture(uEntShadow, vec3(c.xy + rot * k[i] * tx * 0.9, c.z));
	return v / 8.0;
}

// цвет света блоков у точки: ищет источники рядом. обычные (факел, лава, светокамень,
// огонь, печь) дают тёплый оранжевый, красные (красный факел, руда, повторитель) - красноватый
float gGlowWarm = 0.0, gGlowRed = 0.0;
)"
	R"(// p - точка (от блока камеры). вес источника по настоящему расстоянию до его центра,
// плавно до нуля к краю радиуса: цвет меняется без ступенек по блокам
// свет блоков в точке, плавно между клетками (как сглаженное освещение): среднее по 8 соседним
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
	// 5x5x5 вокруг: дальше цвет всё равно почти не меняется, а 7x7x7 - 343 выборки на пиксель
	for (int dy = -2; dy <= 2; dy++)
		for (int dz = -2; dz <= 2; dz++)
			for (int dx = -2; dx <= 2; dx++)
			{
				ivec3 cell = c + ivec3(dx, dy, dz);
				uint id = vox(cell).r;
				if (id == 0u)
					continue;
				vec3 d = vec3(cell) + 0.5 - p;
				float d2 = dot(d, d);
				// красный факел светит на 7, обычный на 14: красный вес сильнее, иначе рядом с обычным его не видно
				if (id == 76u || id == 74u || id == 94u)
					red += 2.5 / (1.0 + d2 * 0.8) * (1.0 - smoothstep(1.0, 3.0, sqrt(d2)));
				else if (id == 50u || id == 89u || id == 91u || id == 10u || id == 11u || id == 51u || id == 62u)
					warm += 1.0 / (1.0 + d2 * 0.5) * (1.0 - smoothstep(0.5, 3.0, sqrt(d2)));
			}
	gGlowWarm = warm;
	gGlowRed = red / 2.5;
	vec3 warmC = vec3(1.75, 0.95, 0.42);
	if (red <= 0.0)
		return warmC;
	return mix(warmC, vec3(1.45, 0.45, 0.34), red / (red + warm));
}

// блок, в который попал луч, освещённый по-простому (для отражений за краем экрана)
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

// ---------------------------------------------------------------- свет по-честному
// кадр игры уже освещён её светом (уровни 0-15, затенение углов). для блоков мира берём
// чистый цвет текстуры (uAlbedo) и освещаем заново: солнце с тенью лучом, небо и отражённый
// свет лучами по полусфере (GI), свет блоков. единицы - линейный HDR перед ACES.
const float SKY_I = 1.0;
// рассеянный свет неба на блоках (GI): по физике небо в 8-10 раз слабее солнца, и AgX
// гасит такие тени в черноту. как у камеры с подсветкой от окружения - примерно 1:4
const float SKY_FILL = 1.7;
const float BLK_I = 1.4;
const float EMIT_I = 1.7;
const vec3 MIN_AMB = vec3(0.010, 0.011, 0.014);


// небо, которое видит поверхность целиком: зенит и горизонт
vec3 skyAmbient()
{
	// по косинусу: зенит и кольцо из шести направлений на средней высоте
	vec3 s = atmosphere(vec3(0.0, 1.0, 0.0)) * 0.3;
	for (int i = 0; i < 6; i++)
	{
		float a = float(i) * 1.0471976;
		s += atmosphere(vec3(cos(a) * 0.86, 0.5, sin(a) * 0.86)) * (0.7 / 6.0);
	}
	return s * SKY_I;
}

// цвет факела/лавы для света блоков, без поиска источников
const vec3 TORCH_C = vec3(1.0, 0.66, 0.36);

vec3 hitAlbedo(Hit h, vec3 hp)
{
	uvec4 L = lut(h.v);
	vec3 c = atlas(faceTex(L, h.n), faceUv(hp - vec3(h.cell), h.n)).rgb;
	if ((L.a & F_GRASS) != 0u && h.n.y > 0.5)
		c *= GRASS_TINT;
	if ((L.a & F_LEAF) != 0u)
		c *= LEAF_TINT;
	if ((L.a & F_TINT) != 0u)
		c *= GLASS_COLORS[int(h.v.g & 15u)];
	if (h.v.r == 251u)
		c = vec3(0.85) * GLASS_COLORS[int(h.v.g & 15u)];
	return toLin(c);
}

// непрямой свет в точке попадания из GI-буфера (если она видна на экране с той же стороны):
// так свет отскакивает много раз, а не один
// где недавно поменялся свет блоков (сломали или поставили факел): xyz от uCamBlock, w - сила.
// там непрямой свет забывает историю, иначе старый свет гаснет секундами
uniform vec4 uKick[8];
uniform int uKickCount;
float lightKick(vec3 p)
{
	float k = 0.0;
	for (int i = 0; i < 8; i++)
	{
		if (i >= uKickCount)
			break;
		k = max(k, uKick[i].w * (1.0 - smoothstep(12.0, 18.0, distance(p, uKick[i].xyz))));
	}
	return k;
}

bool cachedGi(vec3 hp, vec3 nh, out vec3 gi)
{
	gi = vec3(0.0);
	if (uBounceOk == 0)
		return false;
	if (uKickCount > 0 && lightKick(hp) > 0.5)
		return false;
	vec3 q = hp + uBounceOffset;
	vec4 c = uBounceViewProj * vec4(q, 1.0);
	if (c.w <= 0.0)
		return false;
	vec2 uv = c.xy / c.w * 0.5 + 0.5;
	if (uv.x <= 0.0 || uv.y <= 0.0 || uv.x >= 1.0 || uv.y >= 1.0)
		return false;
	vec4 g = texture(uBounceGeom, uv);
	vec3 eyeRel = (uInvView * vec4(0.0, 0.0, 0.0, 1.0)).xyz;
	float expect = length(q - eyeRel);
	float graze = max(abs(dot(normalize(q - eyeRel), nh)), 0.12);
	if (abs(g.x - expect) > (0.025 * expect + 0.12) / graze || dot(g.yzw, nh) < 0.8)
		return false;
	vec4 v = texture(uBounceGi, uv);
	if (v.a < 2.0)
		return false;
	gi = v.rgb;
	return true;
}

// свет, который уходит от точки попадания луча (один отскок): солнце, небо по уровню неба
// у грани, свет блоков. shadow - проверять ли солнце лучом
vec3 hitRadiance(Hit h, vec3 ro, vec3 rd, bool shadow)
{
	uvec4 L = lut(h.v);
	vec3 hp = ro + rd * h.t;
	vec3 a = hitAlbedo(h, hp);
	if ((L.a & F_EMISSIVE) != 0u)
		return a * EMIT_I * 1.6;
	uvec4 air = vox(h.cell + ivec3(h.n));
	float sky = float(air.b >> 4u) / 15.0;
	float blk = float(air.b & 15u) / 15.0;
	vec3 ld = lightDir();
	float ndl = dot(h.n, ld);
	vec3 direct = vec3(0.0);
	if (ndl > 0.0 && sky > 0.05)
	{
		vec3 vis = shadow ? shadowTrace(hp + h.n * 0.01, ld, 64.0) : vec3(smoothstep(0.7, 1.0, sky));
		direct = lightColor() * lightI() * ndl * vis;
	}
	vec3 amb;
	if (!cachedGi(hp, h.n, amb))
	{
		// не на экране: небо по уровню неба у грани, без лишней синевы
		vec3 sa = skyAmbient() * SKY_FILL;
		amb = mix(sa, vec3(dot(sa, vec3(0.3, 0.5, 0.2))), 0.5) * sky * sky * 0.8;
	}
	vec3 bl = TORCH_C * pow(blk, 2.4) * BLK_I;
	return a * (direct + amb + bl + MIN_AMB);
}

vec3 cosineDir(vec3 n, vec2 r)
{
	float phi = 6.2831853 * r.x;
	float st = sqrt(r.y);
	float ct = sqrt(1.0 - r.y);
	vec3 t = normalize(cross(abs(n.y) < 0.9 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0), n));
	vec3 b = cross(n, t);
	return normalize(t * (cos(phi) * st) + b * (sin(phi) * st) + n * ct);
}

// ---------------------------------------------------------------- облака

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

float remap01(float v, float lo, float hi) { return clamp((v - lo) / max(hi - lo, 1e-4), 0.0, 1.0); }

// кучевые облака как настоящие: отдельные шапки в сотни блоков, между ними чистое небо.
// карта погоды решает, где облака и насколько высокие; форма - крупный шум, сужение кверху
// даёт купола, дно плоское; мелкий шум только подъедает края
vec2 cloudWind() { return vec2(uTime * 3.0, uTime * 0.8); }

float cloudDensity(vec3 p)
{
	float wy = float(uCamBlock.y) + p.y;
	float h = (wy - CLOUD_BOTTOM) / (CLOUD_TOP - CLOUD_BOTTOM);
	if (h < 0.0 || h > 1.0)
		return 0.0;
	vec2 xz = vec2(uCamBlock.xz & 8191) + p.xz + cloudWind();
	float wm = texture(uNoise, vec3(xz.x * (1.0 / 8192.0) + 0.31, 0.37, xz.y * (1.0 / 8192.0) + 0.11)).r;
	float wm2 = texture(uNoise, vec3(xz.y * (3.0 / 8192.0) + 0.7, 0.81, xz.x * (3.0 / 8192.0))).r;
	float cov = clamp(mix(0.40, 0.80, uRain) + (wm - 0.5) * 0.9 + (wm2 - 0.5) * 0.35, 0.0, 1.0);
	// где облака гуще, там и выше: башни среди плоских шапок
	float topH = mix(0.30, 1.0, smoothstep(0.35, 0.8, wm2 * 0.6 + cov * 0.6));
	// частоты кратны 1/8192: шум не скачет, когда камера переходит границу обёртки
	vec3 q = vec3(xz.x, wy * 1.3, xz.y) * (1.0 / 8192.0);
	float base = texture(uNoise, q * 5.0).r * 0.62
		+ texture(uNoise, q.zyx * 11.0 + 0.3).r * 0.28
		+ texture(uNoise, q * 26.0 + 0.6).r * 0.10;
	float grad = remap01(h, 0.0, 0.05) * (1.0 - remap01(h, topH * 0.25, topH));
	float thr = 1.0 - cov * 1.5;
	float d = remap01(base * mix(0.55, 1.0, grad) - (1.0 - grad) * 0.35, thr, thr + 0.15);
	if (d <= 0.0)
		return 0.0;
	vec3 qd = q + vec3(0.0, uTime * (0.6 / 8192.0), 0.0);
	float det = texture(uNoise, qd * 41.0).r * 0.7 + texture(uNoise, qd.zxy * 109.0).r * 0.3;
	// снизу края рваные, купола сверху гладкие и круглые
	d = remap01(d, det * mix(0.48, 0.26, h), 1.0);
	return d * mix(0.7, 1.0, cov);
}

// тень облаков на земле: плотность над точкой по лучу к солнцу
float cloudShadow(vec3 p, vec3 l)
{
	if (l.y < 0.05)
		return 1.0;
	float eyeY = float(uCamBlock.y) + p.y;
	float od = 0.0;
	for (int i = 0; i < 3; i++)
	{
		float y = mix(CLOUD_BOTTOM + 10.0, CLOUD_TOP - 60.0, (float(i) + 0.5) / 3.0);
		float t = (y - eyeY) / l.y;
		if (t > 0.0)
			od += cloudDensity(p + l * t);
	}
	return mix(1.0, exp(-od * CLOUD_SIGMA * 60.0), 0.88);
}

float hgCloud(float mu, float g)
{
	float g2 = g * g;
	return (1.0 - g2) / (4.0 * PI * pow(max(1.0 + g2 - 2.0 * g * mu, 1e-4), 1.5));
}

// свет на облаках: они высоко, солнце для них заходит позже, чем для земли. пока оно
// под горизонтом на reach, облака снизу горят красным (вечерняя заря)
vec3 cloudLightDir(float reach) { return uSunDir.y > -reach ? uSunDir : -uSunDir; }
vec3 cloudLight(float reach)
{
	if (uSunDir.y <= -reach)
		return moonLight();
	float glow = smoothstep(-reach, -reach * 0.2, uSunDir.y) * (1.0 - smoothstep(-0.01, 0.08, uSunDir.y));
)"
	R"(	return sunLight() + vec3(1.0, 0.40, 0.22) * 0.16 * glow * (1.0 - uRain);
}

// перистые: тонкий слой высоко над кучевыми, волокна вытянуты по ветру. днём еле видны,
// на закате и в синий час горят тёплым, пока кучевые уже в тени
const float CIRRUS_Y = 1600.0;
vec4 cirrus(vec3 eye, vec3 dir, float tEnd)
{
	float eyeY = float(uCamBlock.y) + eye.y;
	if (dir.y < 0.01 || eyeY > CIRRUS_Y)
		return vec4(0.0, 0.0, 0.0, 1.0);
	float t = (CIRRUS_Y - eyeY) / dir.y;
	if (t > tEnd || t > 60000.0)
		return vec4(0.0, 0.0, 0.0, 1.0);
	vec2 xz = vec2(uCamBlock.xz & 8191) + eye.xz + dir.xz * t + cloudWind() * 2.2;
	// волокна: шум сжат поперёк ветра
	vec2 q = vec2(xz.x * 0.6 + xz.y * 0.8, (-xz.x * 0.8 + xz.y * 0.6) * 3.2) * (1.0 / 8192.0);
	float cov = texture(uNoise, vec3(xz * (1.0 / 16384.0) + 0.17, 0.53)).r;
	float n = texture(uNoise, vec3(q * 3.0, 0.23)).r * 0.55
		+ texture(uNoise, vec3(q * 9.0 + 0.4, 0.61)).r * 0.30
		+ texture(uNoise, vec3(q * 27.0 + 0.7, 0.87)).r * 0.15;
	float d = remap01(n, 0.62 - cov * 0.35 - uRain * 0.2, 0.95) * smoothstep(0.30, 0.6, cov + uRain * 0.3);
	if (d <= 0.0)
		return vec4(0.0, 0.0, 0.0, 1.0);
	vec3 ld = cloudLightDir(0.22);
	float mu = dot(dir, ld);
	float phase = 0.5 + 0.5 * hgCloud(mu, 0.6) * 4.0 * PI;
	vec3 lc = cloudLight(0.22) * SUN_I;
	vec3 amb = atmosphere(vec3(0.0, 1.0, 0.0)) * 0.9;
	vec3 c = lc * phase * 0.55 + amb;
	float a = d * 0.4;
	// даль тает в дымке
	float fade = exp(-t / 30000.0) * smoothstep(0.01, 0.06, dir.y);
	vec3 haze = atmosphere(normalize(vec3(dir.x, max(dir.y, 0.02), dir.z)));
	c = mix(c, haze, 1.0 - exp(-t / 14000.0));
	return vec4(c * a * fade * mix(1.0, 0.5, uRain), 1.0 - a * fade);
}

vec4 cumulus(vec3 eye, vec3 dir, float tEnd, float jitter);
vec4 clouds(vec3 eye, vec3 dir, float tEnd, float jitter)
{
	vec4 cu = cumulus(eye, dir, tEnd, jitter);
	vec4 ci = cirrus(eye, dir, tEnd);
	float eyeY = float(uCamBlock.y) + eye.y;
	// перистые выше: снизу они за кучевыми, сверху - перед ними
	if (eyeY < CIRRUS_Y)
		return vec4(cu.rgb + ci.rgb * cu.a, cu.a * ci.a);
	return vec4(ci.rgb + cu.rgb * ci.a, cu.a * ci.a);
}

vec4 cumulus(vec3 eye, vec3 dir, float tEnd, float jitter)
{
	float eyeY = float(uCamBlock.y) + eye.y;
	if (abs(dir.y) < 1e-4)
		return vec4(0.0, 0.0, 0.0, 1.0);
	float ta = (CLOUD_BOTTOM - eyeY) / dir.y;
	float tb = (CLOUD_TOP - eyeY) / dir.y;
	float t0 = max(min(ta, tb), 0.0);
	float t1 = min(max(ta, tb), min(tEnd, t0 + 1800.0));
	if (t1 <= t0 || t0 > 20000.0)
		return vec4(0.0, 0.0, 0.0, 1.0);

	// шаг не длиннее ~22 блоков: иначе шум сдвига от кадра к кадру даёт штриховку, которую TAA не сводит
	int STEPS = int(clamp((t1 - t0) / 26.0, 20.0, 56.0));
	float dt = (t1 - t0) / float(STEPS);
	float T = 1.0;
	vec3 L = vec3(0.0);
	vec3 ld = cloudLightDir(0.12);
	vec3 lc = cloudLight(0.12) * SUN_I;
	vec3 skyTop = atmosphere(vec3(0.0, 1.0, 0.0));
	vec3 skyHor = atmosphere(normalize(vec3(dir.x, 0.05, dir.z)));
	float mu = dot(dir, ld);
	// вперёд сильно (серебряный край у солнца), немного назад
	float phase = 0.6 + 0.4 * mix(hgCloud(mu, 0.75), hgCloud(mu, -0.25), 0.3) * 4.0 * PI;
	const float lstep[3] = float[](14.0, 48.0, 130.0);
	for (int i = 0; i < 56; i++)
	{
		if (i >= STEPS)
			break;
		vec3 p = eye + dir * (t0 + (float(i) + jitter) * dt);
		float d = cloudDensity(p);
		if (d <= 0.0)
			continue;
		float od = 0.0, prev = 0.0;
		for (int j = 0; j < 3; j++)
		{
			od += cloudDensity(p + ld * lstep[j]) * (lstep[j] - prev);
			prev = lstep[j];
		}
		od *= CLOUD_SIGMA;
		// многократное рассеяние: вторая, мягкая ступень пропускания (Wrenninge)
		float lightT = exp(-od) + 0.30 * exp(-od * 0.25) + 0.08 * exp(-od * 0.06);
		// «пудра»: края у тени светлее глубины, внутрь свет не доходит сразу
		float powder = 1.0 - 0.7 * exp(-d * 6.0 - od * 0.6);
		float hk = (float(uCamBlock.y) + p.y - CLOUD_BOTTOM) / (CLOUD_TOP - CLOUD_BOTTOM);
		// ночью и в сумерки облака подсвечены небом почти целиком, не чёрные силуэты
		float nb = max(nightK(), blueK());
		vec3 amb = mix(skyHor * 0.55 + vec3(0.02) * dayK(), skyTop, hk) * mix(mix(0.18, 0.55, nb), mix(0.75, 1.1, nb), sqrt(hk));
		vec3 c = lc * lightT * powder * phase + amb;
		// закат: облака персиковые, в синий час - розовые снизу, сиреневые сверху
		c = tintLum(c + 1e-6, vec3(1.0, 0.72, 0.52), goldK() * 0.35);
		c = tintLum(c + 1e-6, mix(vec3(1.0, 0.58, 0.60), vec3(0.72, 0.62, 0.95), hk), blueK() * 0.5);
		c *= mix(1.0, 0.45, uRain);
		float a = 1.0 - exp(-d * dt * CLOUD_SIGMA);
		L += T * a * c;
		T *= 1.0 - a;
		if (T < 0.02)
			break;
	}
	// даль растворяется в воздухе: у горизонта облака бледнеют и тонут в дымке
	float fade = exp(-t0 / 16000.0) * smoothstep(0.0, 0.03, dir.y);
	vec3 haze = atmosphere(normalize(vec3(dir.x, max(dir.y, 0.02), dir.z)));
	float hz = 1.0 - exp(-t0 / 7000.0);
	L = mix(L, haze * (1.0 - T), hz * 0.75);
	return vec4(L * fade, mix(1.0, T, fade));
}

// ---------------------------------------------------------------- дальняя земля
// за краем прорисовки под горизонтом - не стена дымки, а земля, уходящая в воздух.
// цвет - средняя трава/лес, свет как у блоков, воздушная перспектива та же, что у мира
vec3 farGround(vec3 dir, float eyeY, float minDist)
{
	float h = max(eyeY - 63.0, 2.0);
	float d = max(h / max(-dir.y, 1e-3), minDist);
	vec3 alb = vec3(0.075, 0.105, 0.045);
	vec3 ld = lightDir();
	vec3 e = lightColor() * SUN_I * max(ld.y, 0.0) * 0.85 * (1.0 - 0.7 * uRain) + skyAmbient() * 1.4;
	vec3 g = alb * e;
	// что лежит у края загруженного в ту сторону: вода или суша (последнее найденное на уровне моря)
	vec2 hd = normalize(dir.xz + vec2(1e-5));
	int sea = 62 - uCamBlock.y;
	int last = 0;
	for (int i = 0; i < 12; i++)
	{
		vec2 q = hd * (16.0 + float(i) * 9.0);
		uint a = vox(ivec3(int(q.x), sea, int(q.y))).r;
		uint b = vox(ivec3(int(q.x), sea + 1, int(q.y))).r;
		if (a == 8u || a == 9u || b == 8u || b == 9u)
			last = 1;
		else if (a != 0u)
			last = 2;
	}
	if (last == 1)
	{
		// море до горизонта: тёмная толща, в ней небо по Френелю (вскользь почти зеркало)
		vec3 r = normalize(vec3(dir.x, max(-dir.y, 0.02), dir.z));
		float fr = 0.02 + 0.98 * pow(1.0 - max(-dir.y, 0.0), 5.0);
		g = mix(toLin(vec3(0.03, 0.09, 0.12)) * e * 0.35, atmosphere(r), clamp(fr, 0.0, 0.9));
	}
	float k = mix(0.0008, 0.0050, uRain) * mix(1.0, 0.45, smoothstep(64.0, 140.0, eyeY));
	vec3 T = exp(-d * k * vec3(0.70, 0.85, 1.10));
	vec3 airCol = atmosphere(normalize(vec3(dir.x, 0.03, dir.z)));
	return g * T + airCol * 0.92 * (1.0 - T);
}

// ---------------------------------------------------------------- вода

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

// ---------------------------------------------------------------- Энд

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

// ---------------------------------------------------------------- кадр

vec3 relFrom(vec2 uv, float depth)
{
	vec4 v = uInvProj * vec4(uv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
	v /= v.w;
	return (uInvView * vec4(v.xyz, 1.0)).xyz;
}

// направление взгляда через точку экрана (в осях мира)
vec3 viewDirAt(vec2 uv)
{
	vec4 v = uInvProj * vec4(uv * 2.0 - 1.0, 1.0, 1.0);
	return normalize(mat3(uInvView) * (v.xyz / v.w));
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
)"
	R"(			vec2 ub = cb.xy / cb.w * 0.5 + 0.5;
			vec2 edge = smoothstep(0.0, 0.08, ub) * (1.0 - smoothstep(0.92, 1.0, ub));
			return vec4(toLin(texture(uOpaque, ub).rgb), edge.x * edge.y);
		}
		prev = q;
		t *= 1.17;
	}
	return vec4(0.0);
}

)";

	static const char *MAIN = R"(// непрямой свет в точке: 5x5 соседей половинного разрешения, только с той же поверхности
// (расстояние и нормаль), свежие (мало кадров) весят меньше - так шум от одного луча не виден
vec3 giAt(vec2 uv, float dist, vec3 gn, vec3 fallback)
{
	ivec2 hs = textureSize(uGi, 0);
	vec2 c = uv * vec2(hs) - 0.5;
	ivec2 b = ivec2(floor(c + 0.5));
	vec3 eyeRel = (uInvView * vec4(0.0, 0.0, 0.0, 1.0)).xyz;
	vec3 here = eyeRel + viewDirAt(uv) * dist;
	vec3 sum = vec3(0.0);
	float ws = 0.0;
	vec3 nearest = fallback;
	float best = 1e9;
	// сосед с той же плоскости: расстояние до плоскости этой точки, а не до глаза
	// (иначе на стенах вскользь все соседи отваливаются и вылезают круги)
	float tol = 0.06 + 0.004 * dist;
	for (int y = -2; y <= 2; y++)
		for (int x = -2; x <= 2; x++)
		{
			ivec2 q = clamp(b + ivec2(x, y), ivec2(0), hs - 1);
			vec4 g = texelFetch(uGeom, q, 0);
			vec4 v = texelFetch(uGi, q, 0);
			vec2 quv = (vec2(q) + 0.5) / vec2(hs);
			vec3 there = eyeRel + viewDirAt(quv) * g.x;
			float plane = abs(dot(there - here, gn));
			float nd = clamp(dot(g.yzw, gn), 0.0, 1.0);
			vec2 dd = vec2(q) - c;
			if (nd > 0.9 && g.x > 0.0)
			{
				float e = plane + dot(dd, dd) * 0.01;
				if (e < best)
				{
					best = e;
					nearest = v.rgb;
				}
			}
			float w = exp(-dot(dd, dd) * 0.3);
			w *= clamp(1.0 - plane / tol, 0.0, 1.0);
			w *= pow(nd, 8.0);
			w *= min(v.a, 10.0) * 0.1 + 0.02;
			sum += v.rgb * w;
			ws += w;
		}
	if (ws > 1e-4)
		return sum / ws;
	return best < 0.5 ? nearest : fallback;
}

vec3 gEnvSky = vec3(0.0);
vec3 gEnvW = vec3(0.0);

// ---------------------------------------------------------------- материалы
// x - шероховатость, y - отражение в лоб (F0), z - металл. по номеру блока
vec3 materialOf(uint id)
{
	if (id == 42u) return vec3(0.30, 0.0, 1.0);                  // железо
	if (id == 41u) return vec3(0.24, 0.0, 1.0);                  // золото
	if (id == 57u || id == 133u) return vec3(0.14, 0.07, 0.0);   // алмаз, изумруд
	if (id == 79u || id == 174u) return vec3(0.05, 0.02, 0.0);   // лёд
	if (id == 49u) return vec3(0.16, 0.045, 0.0);                // обсидиан
	if (id == 20u || id == 241u || id == 102u) return vec3(0.03, 0.04, 0.0);
	if (id == 155u || id == 152u || id == 22u) return vec3(0.38, 0.04, 0.0);
	if (id == 1u || id == 4u || id == 98u || id == 48u || id == 43u || id == 44u || id == 67u || id == 109u || id == 7u) return vec3(0.62, 0.035, 0.0);
	if (id == 14u || id == 15u || id == 16u || id == 21u || id == 56u || id == 73u || id == 129u) return vec3(0.5, 0.04, 0.0);
	if (id == 5u || id == 17u || id == 53u || id == 85u || id == 126u || id == 125u || id == 134u || id == 135u || id == 136u) return vec3(0.6, 0.03, 0.0);
	if (id == 80u || id == 78u) return vec3(0.5, 0.02, 0.0);     // снег
	if (id == 18u) return vec3(0.42, 0.03, 0.0);                 // листва восковая
	if (id == 2u || id == 31u || id == 106u) return vec3(0.68, 0.025, 0.0);
	if (id == 45u || id == 108u || id == 112u || id == 114u) return vec3(0.55, 0.035, 0.0);
	if (id == 251u) return vec3(0.55, 0.03, 0.0);                // бетон
	if (id == 35u) return vec3(0.95, 0.015, 0.0);                // шерсть
	return vec3(0.82, 0.025, 0.0);                               // земля, песок, гравий и прочее матовое
}

// GGX: блик от солнца, уже умноженный на cos (как и рассеянная часть)
vec3 ggxSun(vec3 n, vec3 v, vec3 l, float rough, vec3 f0)
{
	vec3 h = normalize(v + l);
	float nl = max(dot(n, l), 0.0);
	float nv = max(dot(n, v), 1e-3);
	float nh = max(dot(n, h), 0.0);
	float vh = max(dot(v, h), 0.0);
	float a = max(rough * rough, 0.002);
	float a2 = a * a;
	float d = nh * nh * (a2 - 1.0) + 1.0;
	float D = a2 / (3.14159265 * d * d);
	float k = a * 0.5;
	float V = 1.0 / ((nl * (1.0 - k) + k) * (nv * (1.0 - k) + k));
	vec3 F = f0 + (1.0 - f0) * pow(1.0 - vh, 5.0);
	// множитель pi: в этих единицах рассеянный свет без деления на pi
	return D * V * 0.25 * F * nl * 3.14159265;
}

vec3 fresnelRough(float nv, vec3 f0, float rough)
{
	return f0 + (max(vec3(1.0 - rough), f0) - f0) * pow(1.0 - nv, 5.0);
}

float lum3(vec3 c) { return dot(c, vec3(0.2126, 0.7152, 0.0722)); }

// рельеф из текстуры: тёмное - впадина, светлое - выпуклость. по пикселям текстуры, как в паках
// с картами нормалей. ao - затемнение во впадинах
vec3 bumpNormal(uvec4 L, vec3 n, vec3 P, float strength, out float ao)
{
	ao = 1.0;
	vec3 cell = floor(P - n * 0.02);
	vec3 f = clamp(P - cell, 0.0, 0.9999);
	uint idx = faceTex(L, n);
	int ts = textureSize(uAtlas, 0).x / 16;
	ivec2 base = ivec2(int(idx) & 15, int(idx) >> 4) * ts;
	vec2 uv = faceUv(f, n);
	ivec2 t = clamp(ivec2(uv * float(ts)), ivec2(0), ivec2(ts - 1));
	#define HT(o) lum3(texelFetch(uAtlas, base + ((t + (o) + ts) % ts), 0).rgb)
	float h0 = HT(ivec2(0, 0));
	float hr = HT(ivec2(1, 0)), hl = HT(ivec2(-1, 0));
	float hd = HT(ivec2(0, 1)), hu = HT(ivec2(0, -1));
	#undef HT
	float du = (hr - hl) * 0.5;
	float dv = (hd - hu) * 0.5;
	// оси текстуры в мире: как в faceUv
	vec3 tu, tv;
	if (abs(n.y) > 0.5)
	{
		tu = vec3(1.0, 0.0, 0.0);
		tv = vec3(0.0, 0.0, 1.0);
	}
	else if (abs(n.x) > 0.5)
	{
		tu = vec3(0.0, 0.0, n.x > 0.0 ? -1.0 : 1.0);
		tv = vec3(0.0, -1.0, 0.0);
	}
	else
	{
		tu = vec3(n.z > 0.0 ? 1.0 : -1.0, 0.0, 0.0);
		tv = vec3(0.0, -1.0, 0.0);
	}
	float mean = (hr + hl + hd + hu) * 0.25;
	ao = clamp(1.0 - (mean - h0) * 1.6 * strength, 0.6, 1.0);
	return normalize(n - (du * tu + dv * tv) * 1.8 * strength);
}

// видимость солнца из точки (одно число) - для объёмного света
// затенение углов: блоки вокруг клетки перед гранью, как в игре, но плавно по грани.
// GI в полразмера углы размывает, это возвращает чёткую темноту в стыках
bool aoSolid(ivec3 c)
{
	uvec4 v = vox(c);
	return v.r != 0u && (lut(v).a & F_OPAQUE) != 0u;
}
float voxelAo(vec3 P, vec3 n)
{
	vec3 an = abs(n);
	vec3 t = an.x > 0.5 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
	vec3 b = an.z > 0.5 ? vec3(0.0, 1.0, 0.0) : (an.x > 0.5 ? vec3(0.0, 0.0, 1.0) : vec3(0.0, 0.0, 1.0));
	ivec3 c = ivec3(floor(P + n * 0.5));
	vec3 f = P - floor(P + n * 0.5);
	float u = dot(f, t), w = dot(f, b);
	ivec3 it = ivec3(t), ib = ivec3(b);
	float s0 = aoSolid(c - it) ? 1.0 : 0.0, s1 = aoSolid(c + it) ? 1.0 : 0.0;
	float s2 = aoSolid(c - ib) ? 1.0 : 0.0, s3 = aoSolid(c + ib) ? 1.0 : 0.0;
	float c00 = aoSolid(c - it - ib) ? 1.0 : 0.0, c10 = aoSolid(c + it - ib) ? 1.0 : 0.0;
	float c01 = aoSolid(c - it + ib) ? 1.0 : 0.0, c11 = aoSolid(c + it + ib) ? 1.0 : 0.0;
	// вершина: две стороны и угол
	float a00 = (s0 + s2 > 1.5) ? 3.0 : s0 + s2 + c00;
	float a10 = (s1 + s2 > 1.5) ? 3.0 : s1 + s2 + c10;
	float a01 = (s0 + s3 > 1.5) ? 3.0 : s0 + s3 + c01;
	float a11 = (s1 + s3 > 1.5) ? 3.0 : s1 + s3 + c11;
	// плавнее, чем линейно: темнота жмётся к самому стыку
	vec2 q = vec2(u, w);
	vec2 sq = q * q * (3.0 - 2.0 * q);
	float a = mix(mix(a00, a10, sq.x), mix(a01, a11, sq.x), sq.y);
	return 1.0 - a * 0.16;
}

float sunVis(vec3 q, vec3 l, float maxT)
{
	vec3 s = shadowTrace(q, l, maxT);
	return max(s.r, max(s.g, s.b));
}

// рассеяние Хеньи-Гринстейна, на стерадиан
float hgPhase(float mu, float g)
{
	float g2 = g * g;
	return (1.0 - g2) / (4.0 * PI * pow(max(1.0 + g2 - 2.0 * g * mu, 1e-4), 1.5));
}

// полосы света под водой: волны собирают свет в тонкие жилы; на глубине они шире и бледнее
float shaftLines(vec2 p, float depth)
{
	float t = uTime;
	float n = texture(uNoise, vec3(p * 0.05 + vec2(t * 0.012, 0.0), t * 0.006)).r;
	float m = texture(uNoise, vec3(p * 0.11 - vec2(0.0, t * 0.015), 0.5 + t * 0.008)).r;
	float a = sin(p.x * 1.25 + p.y * 0.40 + n * 8.0 + t * 0.55);
	float b = sin(p.y * 1.05 - p.x * 0.55 + m * 7.0 - t * 0.45);
	float sharp = mix(10.0, 2.5, clamp(depth / 14.0, 0.0, 1.0));
	float l = pow(1.0 - abs(a), sharp) + pow(1.0 - abs(b), sharp) * 0.8;
	return 0.12 + l * mix(1.8, 0.8, clamp(depth / 14.0, 0.0, 1.0));
}

// круги от капель на луже: по клетке капля с своим временем, кольцо расходится и гаснет.
// возвращает наклон поверхности по xz
vec2 rainRipples(vec2 p, float t)
{
	vec2 acc = vec2(0.0);
	for (int layer = 0; layer < 2; layer++)
	{
		vec2 q = p * (layer == 0 ? 1.7 : 2.6) + float(layer) * 17.3;
		vec2 g = floor(q), f = fract(q);
		for (int j = -1; j <= 1; j++)
			for (int i = -1; i <= 1; i++)
			{
				vec2 c = g + vec2(i, j);
				float h = hash12(c * 1.7 + 3.1);
				vec2 center = vec2(i, j) + 0.5 + (vec2(hash12(c + 0.37), hash12(c + 9.1)) - 0.5) * 0.7;
				float ph = fract(t * (0.7 + 0.3 * h) + h);
				vec2 d = f - center;
				float r = length(d);
				float R = ph * 1.2;
				float ring = sin((r - R) * 22.0) * exp(-abs(r - R) * 12.0) * (1.0 - ph) * (1.0 - ph) * (1.0 - smoothstep(0.6, 1.2, r));
				acc += d / max(r, 1e-3) * ring;
			}
	}
	return acc;
}

// цвет воздушной дымки: небо у горизонта без ореола солнца, иначе всё к солнцу белеет
vec3 hazeColor(vec3 dir)
{
	vec3 d = normalize(vec3(dir.x, max(dir.y, 0.03), dir.z));
	vec3 c = atmosphere(d);
	vec3 side = atmosphere(normalize(vec3(-dir.z, 0.05, dir.x)));
	c = min(c, side * 1.35 + 1e-4);
	return c;
}

void main()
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
	// для объёмного света сдвиг меняется от кадра к кадру: TAA сводит штриховку в ровный свет
	float vjit = fract(jitter + float(uFrame % 64) * 0.6180340);

	vec3 ld = lightDir();
	vec3 lc = lightColor();
	vec3 col;

	float gameFog = 0.0;
	float edgeF = 0.0;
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
)"
	R"(		vec3 c;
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

	if (isSky)
	{
		// небо всегда своё; от игры берём только то, что ярче её неба: звёзды и луну.
		// её закатный веер к этому времени уже погас
		vec3 sky = atmosphere(dir) + sunDisc(dir) * (1.0 - uRain);
		float starK = (1.0 - smoothstep(-0.50, -0.22, uSunDir.y));
		vec3 extra = max(sceneLin - toLin(uSkyColor) * 1.15 - 0.002, 0.0);
		// только белое: звёзды и луна, цветной веер заката не берём
		vec3 stars = vec3(min(extra.r, min(extra.g, extra.b))) * vec3(0.95, 0.97, 1.0);
		// квадрат луны игры не берём: у нас своя
		stars *= 1.0 - smoothstep(0.970, 0.976, -dot(dir, uSunDir));
		// звёзды игры - крупные квадраты: свои
		stars = starField(dir) * smoothstep(0.0, 0.25, dir.y + 0.1);
		col = sky + stars * starK * (1.0 - uRain) + moonGlow(dir) + moonDisc(dir) + sunGlow(dir);
		if (uUnderwater == 0 && dir.y < 0.0)
		{
			float below = 1.0 - smoothstep(-0.025, 0.0, dir.y);
			float minD = uFogRange.y > uFogRange.x ? uFogRange.y : 256.0;
			col = mix(col, farGround(dir, float(uCamBlock.y) + eye.y, minD), below);
		}
	}
	else
	{
		vec3 n = axisOf(normalAt(vUv, uDepth, rel, depth, dir));
		uvec4 here = vox(ivec3(floor(P - n * 0.02)));
		uvec4 L = lut(here);
		uvec4 front = vox(ivec3(floor(P + n * 0.3)));
		float skyLight = float(front.b >> 4u) / 15.0;
		// за краем тома блоков не видно: прозрачная гладь сверху там - вода
		bool outsideVol = max(abs(P.x), abs(P.z)) >= 119.0;
		// вдали нормаль из глубины у воды шумит (вскользь): там гладь считаем горизонтальной
		bool waterish = ((L.a & F_WATER) != 0u || outsideVol) && opaqueDepth > depth + 1e-6;
		bool water = waterish && (n.y > 0.5 || (dist > 40.0 && P.y + float(uCamBlock.y) < 64.5));
		if (water)
			n = vec3(0.0, 1.0, 0.0);

		// растения, листва, сущности: нормаль из глубины у них скачет от кадра к кадру,
		// поэтому их тень считается без неё (иначе трава мерцает)
		bool solidFace = (L.a & (F_OPAQUE | F_WATER)) != 0u || ((L.a & F_CUBE) != 0u && (L.a & F_ALPHA) == 0u) || (L.a & F_TINT) != 0u;
		// за краем тома (дальше ~120 блоков) блоков в нём нет, но там горы и песок, а не трава:
		// грань по нормали из глубины, иначе вся даль освещена плоско, как картон
		if (outsideVol && !water)
			solidFace = true;
		vec3 trans = vec3(0.0);
		float ndl = solidFace ? dot(n, ld) : 1.0;
		if (dist < 160.0 && ndl > 0.02 && skyLight > 0.05)
		{
			bool leafy = (L.a & F_LEAF) != 0u;
			vec3 start = solidFace ? P + n * 0.02 : P + ld * (leafy ? 0.55 : 0.04) + vec3(0.0, 0.02, 0.0);
			vec3 tA = normalize(cross(ld, vec3(0.0, 1.0, 0.3)));
			vec3 tB = cross(ld, tA);
			float ang = jitter * 6.2831853;
			float rad = leafy ? 0.0 : sqrt(hash12(gl_FragCoord.xy * 0.37 + 11.0)) * 0.022;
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
		if (ndl > 0.02 && dist < 64.0)
		{
			float es = uEntShadowOn != 0 ? entityShadowMap(solidFace ? P + n * 0.035 : P + ld * 0.06, vjit) : -1.0;
			if (es < 0.0 && uEntCount > 0)
				es = entityShadow(solidFace ? P + n * 0.02 : P + vec3(0.0, 0.04, 0.0), ld);
			trans *= max(es, 0.0) + step(es, -0.5);
		}
		// вдали лучей нет: солнце там, где уровень неба полный
		vec3 transFar = mix(trans, vec3(smoothstep(0.75, 1.0, skyLight)), smoothstep(130.0, 160.0, dist));
		trans *= 1.0 - smoothstep(130.0, 160.0, dist);
		float vis = max(trans.r, max(trans.g, trans.b));
		vec4 albT = texelFetch(uAlbedo, ivec2(gl_FragCoord.xy), 0);
		// блок мира (его нарисовал шейдер чанков, а не сущность поверх)
		bool terrain = uDimension == 0 && albT.a > 0.0 && abs(albT.a - dist) < 0.02 * dist + 0.05;
		if (!solidFace)
			skyLight = max(skyLight, float(here.b >> 4u) / 15.0);

		if (!water)
		{
			// игра уже осветила кадр: тёплое солнце там, где оно есть, синева в тени,
			// сквозь цветное стекло - свет его цвета
			vec2 sl = smoothLight(P + n * 0.5);
			if (terrain)
			{
				// свет заново: солнце с тенью и бликом GGX, небо и отскоки из GI, отражение неба,
				// свет блоков. рельеф поверхности - из текстуры
				vec3 alb = toLin(albT.rgb);
				uint eid = here.r;
				vec3 mat = materialOf(eid);
				float rough = mat.x;
				bool metal = mat.z > 0.5;
				vec3 f0 = metal ? alb : vec3(mat.y);
				vec3 gn = solidFace ? n : vec3(0.0, 1.0, 0.0);
				float texAo = 1.0;
				vec3 nb = gn;
				if (solidFace && (L.a & F_OPAQUE) != 0u && dist < 40.0)
					nb = bumpNormal(L, n, P, (1.0 - smoothstep(18.0, 40.0, dist)) * (rough < 0.2 ? 0.3 : 1.0), texAo);
				vec3 V = -dir;
				float nv = max(dot(nb, V), 0.0);
				vec3 gi = giAt(vUv, dist, gn, skyAmbient() * SKY_FILL * skyLight * skyLight);
				if (solidFace && (L.a & F_OPAQUE) != 0u && dist < 48.0)
					texAo *= mix(voxelAo(P, n), 1.0, smoothstep(32.0, 48.0, dist));
				vec3 sunE = lc * lightI() * transFar * (uDimension == 0 ? cloudShadow(P, ld) : 1.0);
				float ndlB = solidFace ? max(dot(nb, ld), 0.0) * step(0.0, ndl) : 0.7;
				vec3 blkL = vec3(0.0);
				if (sl.x > 0.01)
				{
					vec3 bc = dist < 40.0 ? blockLightColor(P + n * 0.5) / 1.75 : TORCH_C;
					blkL = mix(TORCH_C, bc, 0.7) * pow(sl.x, 2.4) * BLK_I;
				}
				vec3 Fenv = fresnelRough(nv, f0, rough);
				vec3 kd = metal ? vec3(0.0) : 1.0 - Fenv;
				col = alb * kd * (sunE * ndlB + (gi + blkL) * texAo + MIN_AMB);
				if (solidFace && ndl > 0.0)
					col += sunE * ggxSun(nb, V, ld, rough, f0);
				// отражение неба: шероховатое размыто до рассеянного неба; под крышей и в пещере гаснет
				vec3 r = reflect(dir, nb);
				gEnvSky = mix(atmosphere(r), skyAmbient(), rough * rough) * skyLight * skyLight * skyLight;
				// у листвы и травы нормаль не настоящая: небо в них не отражается
				gEnvW = solidFace ? Fenv * (metal ? 1.0 : (1.0 - rough) * (1.0 - rough)) * texAo : vec3(0.0);
				if (metal)
					gEnvW += alb * 0.08 * gi;
				col += gEnvSky * gEnvW;
				if ((L.a & F_LEAF) != 0u || eid == 31u || eid == 106u || eid == 111u)
				{
					// листва и трава просвечивают: против солнца светятся сами
					float back = pow(max(dot(dir, ld), 0.0), 4.0);
					col += alb * sunE * (0.08 + 0.9 * back) * 0.45;
				}
				if ((L.a & F_EMISSIVE) != 0u)
					col = alb * EMIT_I;
				else if (eid == 50u || eid == 51u || eid == 76u || eid == 62u || eid == 91u)
				{
					// у факела, огня, печи светится только яркое (пламя), не палка и не камень
					float lum = dot(albT.rgb, vec3(0.333));
					col += alb * smoothstep(0.45, 0.8, lum) * EMIT_I * 2.0;
				}
			}
			else if (dist < 1.2 && uDimension == 0)
			{
				// предмет в руке: игра светит его по свету в клетке игрока, и в комнате или под водой
				// он у неё почти чёрный, хотя стены вокруг освещены отскоками. снимаем её свет
				// (рамп беты) и светим так же, как блоки: солнце с тенью, небо, факелы
				vec2 se = smoothLight(eye);
				float lv = max(se.y * mix(0.27, 1.0, dayK()), se.x);
				float x = 1.0 - lv;
				float gb = max((1.0 - x) / (x * 3.0 + 1.0), 0.05);
				vec3 alb = min(sceneLin / pow(gb, 2.2), vec3(1.0));
				vec3 sv = se.y > 0.05 ? shadowTrace(eye, ld, 110.0) : vec3(0.0);
				vec3 E = lc * lightI() * sv * 0.55 * (uDimension == 0 ? cloudShadow(eye, ld) : 1.0)
					+ skyAmbient() * SKY_FILL * se.y * se.y
					+ TORCH_C * pow(se.x, 2.4) * BLK_I + MIN_AMB;
				if (uUnderwater != 0)
					E = max(E, (atmosphere(vec3(0.0, 1.0, 0.0)) * 0.6 + lc * 0.35) * toLin(vec3(0.45, 0.85, 0.95)) * max(dayK(), 0.1));
				col = alb * E;
			}
			else
			{
			float outside = smoothstep(0.2, 0.8, skyLight);
			vec3 shadowF = mix(vec3(1.0), toLin(vec3(0.70, 0.76, 0.92)), outside * max(dayK(), 0.4) * (1.0 - 0.6 * uRain)) * mix(1.0, 0.72, outside * dayK());
			vec3 sunF = vec3(1.0) + lc * (0.38 * smoothstep(0.0, 0.4, ndl) + 0.1) * outside;
			col = sceneLin * mix(shadowF, sunF, trans);
			}
			if (front.r == 8u || front.r == 9u)
			{
				// под водой игра гасит небесный свет на 3 за блок, и дно у неё тёмное. здесь солнце
)"
	R"(				// доходит сквозь толщу (красное теряется первым), волны собирают его в жилки каустики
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
			float blk = terrain ? 0.0 : sl.x;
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
			if (!terrain && here.r == 76u)
				col += sceneLin * vec3(0.9, 0.18, 0.14) * smoothstep(0.25, 0.7, sceneLin.r);
			if (!terrain && (L.a & F_EMISSIVE) != 0u)
				col *= 2.4;
			if (!terrain && (here.r == 50u || here.r == 51u))
				col += sceneLin * smoothstep(0.3, 0.75, dot(sceneLin, vec3(0.333))) * 3.5;

			uint id = here.r;
			if (terrain)
			{
				// гладкое (металл, лёд, обсидиан, стекло): вместо неба в отражении - мир, лучом и по экрану
				float rgh = materialOf(id).x;
				if (rgh < 0.4 && dist < 72.0 && solidFace)
				{
					vec3 r = reflect(dir, n);
					vec3 refl = gEnvSky;
					Hit rh = trace(P + n * 0.02, r, 48.0, 96);
					if (rh.hit)
						refl = hitRadiance(rh, P + n * 0.02, r, false);
					vec4 ssr = screenReflect(rel + n * 0.03, r, eyeRel);
					refl = mix(refl, ssr.rgb, ssr.a);
					col += (refl - gEnvSky) * gEnvW * (1.0 - smoothstep(0.15, 0.4, rgh));
				}
			}
			else
			{
			// блестящие блоки: железо, золото, алмаз, изумруд, стекло, чуть-чуть бетон
			// f0 - отражение в лоб, cap - предел вскользь (шероховатость): у матового почти нет
			float f0 = 0.0, cap = 0.0;
			if (id == 42u) { f0 = 0.25; cap = 0.45; }
			else if (id == 41u) { f0 = 0.3; cap = 0.5; }
			else if (id == 57u) { f0 = 0.05; cap = 0.2; }
			else if (id == 241u || id == 20u) { f0 = 0.04; cap = 0.2; }
			if (f0 > 0.0 && dist < 72.0)
			{
				bool metal = id == 41u || id == 42u;
				vec3 r = reflect(dir, n);
				vec3 refl = atmosphere(r) * mix(0.15, 1.0, skyLight);
				Hit rh = trace(P + n * 0.02, r, 48.0, 96);
				if (rh.hit)
					refl = hitRadiance(rh, P + n * 0.02, r, false);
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
			vec3 bottomG = texture(uOpaque, ruv).rgb;
			if (gameFog > 0.0 && gameFog < 0.85)
				bottomG = clamp((bottomG - uFogColor * gameFog) / (1.0 - gameFog), 0.0, 1.0);
			vec3 bottom = toLin(bottomG);
			float thickR = max(length(relFrom(ruv, texture(uOpaqueDepth, ruv).r) - eyeRel) - dist, 0.0);
			vec3 absorb = exp(-thickR * vec3(0.46, 0.17, 0.13));
			// толща светится рассеянным светом: от неба всегда, от солнца - только где на воду падает солнце
			vec3 scatter = toLin(vec3(0.06, 0.24, 0.28)) * (1.0 - exp(-thickR * 0.3)) * (skyAmbient() * 0.7 + lc * lightI() * 0.45 * vis) * (0.3 + 0.7 * skyLight);
			vec3 under = bottom * absorb + scatter;

			vec3 r = reflect(dir, wn);
			r.y = abs(r.y) + 0.01;
			r = normalize(r);
			vec3 refl = atmosphere(r) * mix(0.15, 1.0, skyLight);
			vec4 cl = clouds(P, r, 1e6, 0.5);
			refl = refl * cl.a + cl.rgb * skyLight;
			Hit rh = trace(P + vec3(0.0, 0.05, 0.0), r, 80.0, 140);
			if (rh.hit)
				refl = hitRadiance(rh, P + vec3(0.0, 0.05, 0.0), r, false);
			vec4 ssr = screenReflect(rel + vec3(0.0, 0.05, 0.0), r, eyeRel);
			refl = mix(refl, ssr.rgb, ssr.a);

			float cosv = clamp(dot(-dir, wn), 0.0, 1.0);
			float fres = 0.02 + 0.98 * pow(1.0 - cosv, 5.0);
			col = mix(under, refl, clamp(fres * 1.35 + 0.03, 0.0, 0.85));
			float s = max(dot(r, ld), 0.0);
			// блики солнца на волнах: узкие и яркие, без белого пятна вокруг
			col += lc * lightI() * (pow(s, 2500.0) * 90.0 + pow(s, 400.0) * 0.5) * vis * skyLight;
		}

		// мокро: под дождём и пару минут после (uWet). пористое темнеет, гладкое блестит плёнкой,
		// на плоских верхах в низинах шума - лужи с отражением; пока идёт дождь, по ним бегут круги
		if (uWet > 0.01 && !water && solidFace && terrain && skyLight > 0.7 && dist < 110.0)
		{
			float wetK = uWet * smoothstep(0.7, 0.95, skyLight) * (1.0 - smoothstep(80.0, 110.0, dist));
			vec2 wxz = vec2(uCamBlock.xz & 1023) + P.xz;
			uint wid = here.r;
			bool sandy = wid == 12u || wid == 13u || wid == 78u || wid == 80u;
			float pn = texture(uNoise, vec3(wxz * (23.0 / 1024.0), 0.21)).r * 0.7 + texture(uNoise, vec3(wxz * (71.0 / 1024.0), 0.63)).r * 0.3;
			float puddle = 0.0;
			if (n.y > 0.5 && !sandy)
				puddle = smoothstep(0.475 - 0.05 * wetK, 0.49 - 0.05 * wetK, pn) * smoothstep(0.35, 0.8, wetK);
			// мокрое темнее; под водой лужи - ещё темнее, свет уходит в воду
			col *= mix(1.0, sandy ? 0.55 : 0.70, wetK) * mix(1.0, 0.55, puddle);

			vec3 wn = n;
			if (n.y > 0.5)
			{
				vec2 rp = rainRipples(wxz, uTime) * uRain;
				// плёнка на неровном камне чуть рябит, гладь лужи ровная
				vec2 bumpy = (vec2(texture(uNoise, vec3(wxz * 0.5, 0.4)).r, texture(uNoise, vec3(wxz * 0.5, 0.8)).r) - 0.5) * 0.25 * (1.0 - puddle);
				wn = normalize(vec3(-(rp.x * 0.35 + bumpy.x), 1.0, -(rp.y * 0.35 + bumpy.y)));
			}
			vec3 r = reflect(dir, wn);
			if (n.y > 0.5)
				r.y = abs(r.y) + 0.01;
			r = normalize(r);
			vec3 refl = atmosphere(r) * skyLight;
			if (puddle > 0.05)
			{
				vec4 cl = clouds(P, r, 1e6, 0.5);
				refl = refl * cl.a + cl.rgb * skyLight;
				if (dist < 64.0)
				{
					Hit rh = trace(P + n * 0.03, r, 48.0, 96);
					if (rh.hit)
						refl = hitRadiance(rh, P + n * 0.03, r, false);
				}
			}
			vec4 ssr = screenReflect(rel + n * 0.03, r, eyeRel);
			refl = mix(refl, ssr.rgb, ssr.a);
			float cosv = clamp(dot(-dir, wn), 0.0, 1.0);
			float fres = 0.02 + 0.98 * pow(1.0 - cosv, 5.0);
			// лужа - зеркало: небо в ней видно и сверху (чуть сильнее Френеля, как глаз её видит)
			fres = mix(fres, 0.16 + 0.84 * pow(1.0 - cosv, 4.0), puddle);
			float film = wetK * (n.y > 0.5 ? 0.5 : 0.3);
			vec3 blurred = mix(refl, vec3(lum3(refl)) * 0.9, 0.25);
			col = mix(col, mix(blurred, refl, puddle), clamp(fres * mix(film, 1.0, puddle), 0.0, 0.95));
			// блик солнца: на плёнке размытый, на луже острый
			float sp = max(dot(r, ld), 0.0);
			col += lc * lightI() * pow(sp, mix(180.0, 1800.0, puddle)) * mix(0.6, 30.0, puddle) * vis * wetK;
		}

		// дымка: тёплая к солнцу
		if (uUnderwater == 0)
		{
		// воздушная перспектива: синее рассеивается сильнее, у земли воздух плотнее
		float midY = float(uCamBlock.y) + (eye.y + P.y) * 0.5;
		float k = mix(0.0006, 0.0050, uRain) * mix(1.0, 0.45, smoothstep(64.0, 140.0, midY));
		vec3 T = exp(-dist * k * vec3(0.70, 0.85, 1.10));
		vec3 airCol = hazeColor(dir);
		col = col * T + airCol * 0.92 * (1.0 - T);
		// у края прорисовки мир уходит в небо (выше горизонта) или в дальнюю землю (ниже), а не в стену тумана
		// цвет края берём ровно тот, что был бы у неба в этом пикселе (то же, что рисует ветка неба),
		// иначе дальние холмы и деревья проступают полупрозрачными призраками
		vec3 edgeC = atmosphere(dir) + sunGlow(dir);
		if (dir.y < 0.0)
		{
			float minD = uFogRange.y > uFogRange.x ? uFogRange.y : 256.0;
			edgeC = mix(edgeC, farGround(dir, float(uCamBlock.y) + eye.y, minD), 1.0 - smoothstep(-0.025, 0.0, dir.y));
		}
		edgeF = smoothstep(0.55, 0.95, gameFog);
		col = mix(col, edgeC, edgeF);
		}
	}

	if (uUnderwater == 0)
	{
		// у края прорисовки мир растворён в небе - облака за ним тоже проступают
		vec4 cl = clouds(eye, dir, isSky ? 1e6 : dist / max(1.0 - edgeF, 1e-3), vjit);
		col = col * cl.a + cl.rgb;

		// лучи солнца в воздухе: дымка, освещённая солнцем, с тенями блоков вдоль взгляда.
		// сквозь просветы в кронах - столбы света; где вдоль луча свет и тень чередуются
		// (под деревьями, у кромок), дымка гуще - там лучи и видны
		if (uSunDir.y > -0.04 && dist > 0.5)
		{
			float len = min(isSky ? 72.0 : dist, 72.0);
			const int VS = 12;
			float lit = 0.0, sw = 0.0, flips = 0.0, prevV = -1.0, litN = 0.0;
			for (int i = 0; i < VS; i++)
			{
				// шаги гуще у глаза: ближние столбы чёткие
)"
	R"(				float f = (float(i) + vjit) / float(VS);
				float t = len * f * f;
				float w = 2.0 * f;
				float v = sunVis(eye + dir * t, uSunDir, 64.0);
				// столбы плотные вблизи, вдали их не различить - иначе к солнцу даль заливает пеленой
				lit += v * w * exp(-t * 0.035);
				sw += w;
				litN += v;
				if (prevV >= 0.0)
					flips += abs(v - prevV);
				prevV = v;
			}
			lit = lit / sw * len;
			// столбы там, где вдоль взгляда свет и тень вперемешку: в лесу, в пещере у проёма, в комнате у окна
			float p = litN / float(VS);
			float shafty = clamp(max(flips / 4.0, 2.0 * p * (1.0 - p)), 0.0, 1.0);
			// глаз в тени (под кронами, в помещении) - глаз привыкает к темноте, столбы ярче
			float eyeSky = float(vox(ivec3(floor(eye))).b >> 4u) / 15.0;
			float inside = 1.0 - smoothstep(0.6, 1.0, eyeSky);
			float sigma = (0.0004 + 0.0012 * goldK() + 0.013 * shafty * (0.6 + 0.4 * goldK()) * (1.0 + 0.6 * inside)) * (1.0 - uRain);
			float ph = min(hgPhase(dot(dir, uSunDir), 0.65), 1.2) + 0.02;
			col += sunLight() * SUN_I * PI * ph * sigma * lit;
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

		// лучи в толще: волны на поверхности собирают свет в тонкие полосы, под водой они идут
		// колышущимися завесами к солнцу (с преломлением), глубже расплываются и гаснут.
		// на пути - тени блоков под водой и над ней (мостки, деревья)
		vec3 ls = -refract(-ld, vec3(0.0, 1.0, 0.0), 1.0 / 1.33);
		float skyHere = float(vox(ivec3(floor(eye))).b >> 4u) / 15.0;
		if (dayK() > 0.02)
		{
			ivec3 cb = ivec3(floor(eye));
			float surf = -1e9;
			for (int k = 0; k <= 32; k++)
			{
				uint w = vox(cb + ivec3(0, k, 0)).r;
				if (w != 8u && w != 9u)
				{
					surf = float(cb.y + k) - 0.1;
					break;
				}
			}
			if (surf > -1e8)
			{
				float len = min(d, 36.0);
				const int SH = 20;
				vec3 acc = vec3(0.0);
				float sw = 0.0;
				for (int i = 0; i < SH; i++)
				{
					float f = (float(i) + vjit) / float(SH);
					float t = len * f * f;
					float w = 2.0 * f;
					sw += w;
					vec3 q = eye + dir * t;
					float up = surf - q.y;
					if (up <= 0.0)
						continue;
					float path = up / max(ls.y, 0.15);
					float v = sunVis(q, ls, path);
					if (v <= 0.0)
						continue;
					vec3 sp = q + ls * path;
					v *= sunVis(vec3(sp.x, surf + 0.3, sp.z), ld, 48.0);
					acc += exp(-(path + t) * vec3(0.32, 0.07, 0.05)) * v * shaftLines(vec2(uCamBlock.xz & 1023) + sp.xz, up) * w;
				}
				acc = acc / max(sw, 1e-3) * len;
				float ph = hgPhase(dot(dir, ls), 0.75) * 4.0 * PI + 0.15;
				col += lc * SUN_I * toLin(vec3(0.55, 0.95, 1.0)) * ph * 0.018 * acc * (1.0 - uRain * 0.6);
			}
		}
		// ровное свечение толщи под всем этим, к солнцу ярче
		{
			float ph = hgPhase(dot(dir, ls), 0.7) * 4.0 * PI;
			vec3 glow = lc * SUN_I * toLin(vec3(0.35, 0.80, 0.85)) * (1.0 - exp(-d * 0.06));
			col += glow * (0.008 + 0.018 * ph) * smoothstep(0.0, 0.3, skyHere) * (1.0 - uRain * 0.6);
		}
	}

	outColor = vec4(col, 1.0);
}
)";

	// непрямой свет: на каждый пиксель половинного разрешения один луч по полусфере (косинус),
	// попал - свет от блока с одним отскоком, ушёл - небо. копится по кадрам: прошлый кадр
	// находится перепроекцией, и если там та же поверхность (расстояние и нормаль), берётся оттуда.
	static const char *GI_MAIN = R"(
layout(location = 1) out vec4 outGeom;
uniform sampler2D uGiHist;
uniform sampler2D uGeomHist;
uniform mat4 uPrevViewProj;
uniform vec3 uPrevOffset;
uniform int uHistValid;

void main()
{
	ivec2 fp = ivec2(gl_FragCoord.xy) * 2;
	vec2 uv = (vec2(fp) + 0.5) * uTexel;
	float depth = texelFetch(uDepth, fp, 0).r;
	if (depth >= 0.99999)
	{
		outColor = vec4(0.0);
		outGeom = vec4(0.0);
		return;
	}
	vec3 rel = relFrom(uv, depth);
	vec3 eyeRel = (uInvView * vec4(0.0, 0.0, 0.0, 1.0)).xyz;
	vec3 view = rel - eyeRel;
	float dist = length(view);
	vec3 dir = view / max(dist, 1e-4);
	vec3 n = axisOf(normalAt(uv, uDepth, rel, depth, dir));
	vec3 P = uCamFrac + rel;
	uvec4 here = vox(ivec3(floor(P - n * 0.02)));
	uvec4 L = lut(here);
	bool solidFace = (L.a & (F_OPAQUE | F_WATER)) != 0u || ((L.a & F_CUBE) != 0u && (L.a & F_ALPHA) == 0u) || (L.a & F_TINT) != 0u;
	// трава, цветы, сущности: нормаль из глубины у них скачет, свет собираем сверху
	vec3 gn = solidFace ? n : vec3(0.0, 1.0, 0.0);
	vec3 ro = solidFace ? P + n * 0.01 : P + vec3(0.0, 0.08, 0.0);

	vec2 rnd = fract(vec2(ign(vec2(fp)), ign(vec2(fp) + vec2(37.0, 11.0))) + vec2(0.7548776662, 0.5698402910) * float(uFrame % 4096));
	vec3 d = cosineDir(gn, rnd);
	const float GI_DIST = 48.0;
	Hit h = trace(ro, d, GI_DIST, 96);
	vec3 rad;
	if (h.hit)
		rad = hitRadiance(h, ro, d, true);
	else
	{
		// луч кончился, не попав: небо, если там, куда он дошёл, небо видно (в пещере - нет)
		float skyEnd = float(vox(ivec3(floor(ro + d * min(h.t, GI_DIST - 0.5)))).b >> 4u) / 15.0;
		// небо в тени чуть менее синее: в жизни туда ещё подсвечивает освещённая земля вокруг
		vec3 sky = atmosphere(d) * SKY_I * SKY_FILL;
		sky = mix(sky, vec3(dot(sky, vec3(0.2126, 0.7152, 0.0722))), 0.4);
		rad = sky * skyEnd * skyEnd;
	}
	rad = min(rad, vec3(5.0));

	vec4 hist = vec4(0.0);
	if (uHistValid != 0)
	{
		vec3 prevRel = P + uPrevOffset;
		vec4 pc = uPrevViewProj * vec4(prevRel, 1.0);
		if (pc.w > 0.0)
		{
			vec2 puv = pc.xy / pc.w * 0.5 + 0.5;
			if (puv.x > 0.0 && puv.y > 0.0 && puv.x < 1.0 && puv.y < 1.0)
			{
				vec4 g = texture(uGeomHist, puv);
				float expect = length(prevRel - eyeRel);
				// вскользь расстояние между соседними пикселями растёт: допуск по углу взгляда
				float graze = max(abs(dot(dir, gn)), 0.12);
				if (abs(g.x - expect) < (0.02 * expect + 0.1) / graze && dot(g.yzw, gn) > 0.8)
					hist = texture(uGiHist, puv);
			}
		}
	}
	float cnt = min(hist.a + 1.0, 30.0);
	// свет рядом только что поменялся: старое быстро забываем
	if (uKickCount > 0)
		cnt = min(cnt, mix(30.0, 2.0, lightKick(P)));
	outColor = vec4(mix(hist.rgb, rad, 1.0 / cnt), cnt);
	outGeom = vec4(dist, gn);
}
)";

	// адаптация глаза: средняя яркость кадра (верхний мип HDR) -> экспозиция, плавно по кадрам.
	// в тёмной комнате глаз привыкает, на солнце - обратно
	static const char *SKY_MAIN = R"(// небо вокруг камеры на кадр (Хиллер 2020): широта плотнее у горизонта, долгота от солнца
void main()
{
	vec2 uv = vUv;
	float rCam = cameraRadius();
	float vHorizon = sqrt(rCam * rCam - Rg * Rg);
	float beta = acos(clamp(vHorizon / rCam, -1.0, 1.0));
	float zha = PI - beta;
	float vza;
	if (uv.y < 0.5)
	{
		float c = 1.0 - 2.0 * uv.y;
		c = 1.0 - c * c;
		vza = zha * c;
	}
	else
	{
		float c = uv.y * 2.0 - 1.0;
		vza = zha + beta * c * c;
	}
	float dphi = uv.x * uv.x * PI;
	// солнце и луна лежат в одной плоскости по азимуту: карта по солнцу годится обоим
	float az = atan(uSunDir.z, uSunDir.x) + dphi;
	vec3 D = vec3(cos(az) * sin(vza), cos(vza), sin(az) * sin(vza));
	vec3 L, T;
	integrateAtmo(vec3(0.0, rCam, 0.0), D, uSunDir, SUN_I * PI, 40, L, T);
	// луна: её небо глаз видит синеватым и почти без цвета
	float m = (1.0 - smoothstep(-0.15, 0.0, uSunDir.y));
	if (m > 0.0)
	{
		vec3 Lm, Tm;
		integrateAtmo(vec3(0.0, rCam, 0.0), D, -uSunDir, SUN_I * PI * MOON_K, 24, Lm, Tm);
		float l = dot(Lm, vec3(0.2126, 0.7152, 0.0722));
		L += vec3(l) * vec3(0.7, 0.82, 1.15) * m;
	}
	outColor = vec4(L, 1.0);
}
)";

	static const char *RAIN_VERTEX = R"(#version 120
// дождь и снег поверх готового кадра (после трассировки), фиксированный конвейер игры
void main()
{
	gl_Position = ftransform();
	gl_TexCoord[0] = gl_TextureMatrix[0] * gl_MultiTexCoord0;
	gl_FrontColor = gl_Color;
}
)";

	static const char *RAIN_FRAGMENT = R"(#version 120
uniform sampler2D uTex;
uniform sampler2D uDepth;
uniform vec2 uTexel;
void main()
{
	// глубина сцены своя (кадр рисовался в текстуру): за блоками струй нет
	if (gl_FragCoord.z > texture2D(uDepth, gl_FragCoord.xy * uTexel).r)
		discard;
	vec4 t = texture2D(uTex, gl_TexCoord[0].xy) * gl_Color;
	// капли в воздухе почти бесцветные: синий оттенок текстуры убран
	float l = dot(t.rgb, vec3(0.299, 0.587, 0.114));
	// струи светлее фона и прозрачные: тёмными их делал свет игры (gl_Color)
	float tex = dot(texture2D(uTex, gl_TexCoord[0].xy).rgb, vec3(0.333));
	float lit = max(max(gl_Color.r, gl_Color.g), gl_Color.b);
	vec3 c = vec3(0.80, 0.84, 0.90) * mix(0.75, 1.0, tex) * mix(0.35, 1.0, lit);
	gl_FragColor = vec4(c, t.a * 0.30);
}
)";

	static const char *TRANS_MAIN = R"(// карта пропускания атмосферы (Хиллер 2020): по высоте и углу
void main()
{
	vec2 uv = vUv;
	float H = sqrt(Rt * Rt - Rg * Rg);
	float rho = H * uv.y;
	float r = sqrt(rho * rho + Rg * Rg);
	float dMin = Rt - r, dMax = rho + H;
	float d = dMin + uv.x * (dMax - dMin);
	float mu = d == 0.0 ? 1.0 : (H * H - rho * rho - d * d) / (2.0 * r * d);
	mu = clamp(mu, -1.0, 1.0);
	vec3 P = vec3(0.0, r, 0.0);
	vec3 D = vec3(sqrt(1.0 - mu * mu), mu, 0.0);
	float tEnd = max(raySphere(P, D, Rt), 0.0);
	const int N = 48;
	float dt = tEnd / float(N);
	vec3 od = vec3(0.0);
	for (int i = 0; i < N; ++i)
	{
		vec3 q = P + D * (float(i) + 0.5) * dt;
		vec3 rs, ext;
		float ms;
		sampleMedium(length(q) - Rg, rs, ms, ext);
		od += ext * dt;
	}
	outColor = vec4(exp(-od), 1.0);
}
)";

	static const char *MS_MAIN = R"(// многократное рассеяние (Хиллер 2020, 5.5): изотропный второй порядок и ряд 1 / (1 - f_ms)
void main()
{
	vec2 uv = vUv;
	float muS = uv.x * 2.0 - 1.0;
	float r = Rg + max(uv.y * (Rt - Rg), 0.002);
	vec3 P = vec3(0.0, r, 0.0);
	vec3 sunD = vec3(0.0, muS, sqrt(max(0.0, 1.0 - muS * muS)));
	const float isoPhase = 1.0 / (4.0 * PI);
	const float groundAlbedo = 0.3;
	vec3 Lsum = vec3(0.0), fsum = vec3(0.0);
	const int SQ = 8;
	for (int i = 0; i < SQ * SQ; ++i)
	{
		float a = (float(i % SQ) + 0.5) / float(SQ);
		float b = (float(i / SQ) + 0.5) / float(SQ);
		float th = acos(1.0 - 2.0 * b);
		float phi = 2.0 * PI * a;
		vec3 D = vec3(cos(phi) * sin(th), cos(th), sin(phi) * sin(th));
		float tTop = raySphere(P, D, Rt);
		float tG = raySphere(P, D, Rg);
		float tEnd = tG > 0.0 ? tG : max(tTop, 0.0);
		const int N = 20;
		float dt = tEnd / float(N);
		vec3 L = vec3(0.0), f = vec3(0.0), T = vec3(1.0);
		for (int s = 0; s < N; ++s)
		{
			vec3 q = P + D * (float(s) + 0.5) * dt;
			float rq = length(q);
			vec3 rs, ext;
			float ms;
			sampleMedium(rq - Rg, rs, ms, ext);
			vec3 scat = rs + vec3(ms);
			vec3 sunT = transmittance(rq, dot(q / rq, sunD)) * planetShadow(q, sunD);
			vec3 S = sunT * scat * isoPhase;
			vec3 st = exp(-ext * dt);
			vec3 e = max(ext, vec3(1e-7));
			L += T * (S - S * st) / e;
			f += T * (scat - scat * st) / e;
			T *= st;
		}
		if (tG > 0.0)
		{
			vec3 g = P + D * tG;
			vec3 n = normalize(g);
			float c = clamp(dot(n, sunD), 0.0, 1.0);
			L += T * transmittance(Rg, dot(n, sunD)) * c * groundAlbedo / PI;
		}
		Lsum += L;
		fsum += f;
	}
	vec3 L2 = Lsum / float(SQ * SQ);
	vec3 fms = fsum / float(SQ * SQ);
	outColor = vec4(L2 / max(vec3(1.0) - fms, vec3(1e-3)), 1.0);
}
)";

	static const char *ATROUS_MAIN = R"(// шумодав непрямого света: à-trous с краями по плоскости, нормали и яркости (как SVGF).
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
)";

	static const char *TAA_MAIN = R"(// сглаживание по времени (TAA): камера каждый кадр сдвинута на долю пикселя, история
// перепроецируется по глубине и зажимается в окрестность текущего кадра (YCoCg) против шлейфов
uniform sampler2D uCur;
uniform sampler2D uHist;
uniform mat4 uPrevVP;        // прошлый кадр без сдвига
uniform vec3 uPrevOff;       // от блока камеры сейчас к прошлому
uniform vec2 uJit;           // сдвиг этого кадра в долях экрана
uniform int uTaaValid;

vec3 sampleCatmullRom(vec2 uv)
{
	vec2 texSize = vec2(textureSize(uHist, 0));
	vec2 samplePos = uv * texSize;
	vec2 tp1 = floor(samplePos - 0.5) + 0.5;
	vec2 f = samplePos - tp1;
	vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
	vec2 w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
	vec2 w2 = f * (0.5 + f * (2.0 - 1.5 * f));
	vec2 w3 = f * f * (-0.5 + 0.5 * f);
	vec2 w12 = w1 + w2;
	vec2 tp0 = (tp1 - 1.0) / texSize, tp3 = (tp1 + 2.0) / texSize, tp12 = (tp1 + w2 / w12) / texSize;
	vec3 r = textureLod(uHist, vec2(tp12.x, tp0.y), 0.0).rgb * (w12.x * w0.y) + textureLod(uHist, vec2(tp0.x, tp12.y), 0.0).rgb * (w0.x * w12.y)
		+ textureLod(uHist, tp12, 0.0).rgb * (w12.x * w12.y) + textureLod(uHist, vec2(tp3.x, tp12.y), 0.0).rgb * (w3.x * w12.y)
		+ textureLod(uHist, vec2(tp12.x, tp3.y), 0.0).rgb * (w12.x * w3.y);
	float ws = w12.x * w0.y + w0.x * w12.y + w12.x * w12.y + w3.x * w12.y + w12.x * w3.y;
	return max(r / ws, vec3(0.0));
}

vec3 toYCoCg(vec3 c) { return vec3(dot(c, vec3(0.25, 0.5, 0.25)), dot(c, vec3(0.5, 0.0, -0.5)), dot(c, vec3(-0.25, 0.5, -0.25))); }
vec3 fromYCoCg(vec3 c) { return vec3(c.x + c.y - c.z, c.x + c.z, c.x - c.y - c.z); }
float lumT(vec3 c) { return dot(c, vec3(0.2126, 0.7152, 0.0722)); }
vec3 tonemapK(vec3 c) { return c / (1.0 + lumT(c)); }
vec3 untonemapK(vec3 c) { return c / max(1.0 - lumT(c), 1e-4); }

void main()
{
	ivec2 pix = ivec2(gl_FragCoord.xy);
	ivec2 res = textureSize(uCur, 0);
	vec2 uv = (vec2(pix) + 0.5) / vec2(res);
	vec3 s[9];
	float l1 = -1.0, l2 = -1.0;
	int i1 = 0;
	// ближайшая поверхность в окрестности: по ней перепроекция (края на фоне неба не тянутся)
	float closest = 1.0;
	ivec2 qc = pix;
	for (int k = 0; k < 9; ++k)
	{
		ivec2 q = clamp(pix + ivec2(k % 3 - 1, k / 3 - 1), ivec2(0), res - 1);
		s[k] = tonemapK(texelFetch(uCur, q, 0).rgb);
		float l = lumT(s[k]);
		if (l > l1) { l2 = l1; l1 = l; i1 = k; }
		else if (l > l2) l2 = l;
		float d = texelFetch(uDepth, q, 0).r;
		if (d < closest) { closest = d; qc = q; }
	}
	// одиночная точка много ярче соседей - светлячок шума
	float lim = l2 * 1.6 + 0.004;
	if (l1 > lim)
		s[i1] *= lim / l1;
	vec3 m1 = vec3(0.0), m2 = vec3(0.0);
	for (int k = 0; k < 9; ++k)
	{
		vec3 y = toYCoCg(s[k]);
		m1 += y;
		m2 += y * y;
	}
	m1 /= 9.0;
	m2 /= 9.0;
	vec3 sigma = sqrt(max(m2 - m1 * m1, vec3(0.0)));
	vec3 cur = s[4];

	vec3 outc = cur;
	if (uTaaValid != 0)
	{
		vec2 puv;
		vec2 quv = (vec2(qc) + 0.5) / vec2(res);
		if (closest >= 0.99999)
		{
			vec4 pc = uPrevVP * vec4(viewDirAt(uv), 0.0);
			puv = pc.w > 0.0 ? pc.xy / pc.w * 0.5 + 0.5 : vec2(-1.0);
		}
		else
		{
			vec3 rel = relFrom(quv, closest);
			vec4 pc = uPrevVP * vec4(rel + uPrevOff, 1.0);
			puv = pc.w > 0.0 ? pc.xy / pc.w * 0.5 + 0.5 + (uv - quv) : vec2(-1.0);
		}
		// в пикселе показана точка, сдвинутая на дрожание кадра: история пикселя - на столько же дальше
		puv += uJit * 0.5;
		if (all(greaterThanEqual(puv, vec2(0.0))) && all(lessThan(puv, vec2(1.0))))
		{
			vec3 hist = tonemapK(sampleCatmullRom(puv));
			if (!any(isnan(hist)))
			{
				float motion = length((puv - uv) * vec2(res));
				float gamma = mix(2.0, 1.1, clamp(motion / 2.0, 0.0, 1.0));
				hist = fromYCoCg(clamp(toYCoCg(hist), m1 - sigma * gamma, m1 + sigma * gamma));
				float a = mix(0.05, 0.2, clamp(motion / 8.0, 0.0, 1.0));
				outc = mix(hist, cur, a);
			}
		}
	}
	outColor = vec4(untonemapK(outc), 1.0);
}
)";

	static const char *ADAPT = R"(#version 330 core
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
)";

	static const char *TERRAIN_VERTEX = R"(#version 120
uniform mat4 uInvView;
uniform vec3 uCamPos;
uniform float uTime;
varying vec2 vUv;
// точка в координатах глаза: расстояние считается в пикселе (длина между вершинами не линейна,
// у близких больших граней выходили дуги)
varying vec3 vPos;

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
	vPos = vp.xyz;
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
varying vec3 vPos;

void main()
{
	float vFog = length(vPos);
	vec4 t = texture2D(uTex, vUv);
	vec4 c = t * gl_Color;
	float f = 1.0;
	if (uFogMode == 1)
		f = clamp((gl_Fog.end - vFog) * gl_Fog.scale, 0.0, 1.0);
	else if (uFogMode == 2)
		f = clamp(exp(-gl_Fog.density * vFog), 0.0, 1.0);
	gl_FragData[0] = vec4(mix(gl_Fog.color.rgb, c.rgb, f), c.a);
	// цвет без света: свет у игры серый (уровень, сторона, углы), а цветное в цвете вершины -
	// подкраска травы и листвы по биому. её оттенок оставляем, яркость берём типичную
	vec3 k = gl_Color.rgb;
	float m = max(max(k.r, k.g), max(k.b, 0.001));
	float lo = min(min(k.r, k.g), k.b);
	vec3 tint = 1.0 - lo / m > 0.06 ? k / m * 0.76 : vec3(1.0);
	gl_FragData[1] = vec4(t.rgb * tint, vFog);
}
)";

	static const char *FINAL = R"(#version 330 core
in vec2 vUv;
out vec4 outColor;
uniform sampler2D uHdr;
uniform sampler2D uExpTex;
uniform float uExposure;
uniform float uNight;

// AgX (как в PTEngine): мягкий плёночный переход в белое, цвета не плывут
vec3 agxContrast(vec3 x)
{
	vec3 x2 = x * x;
	vec3 x4 = x2 * x2;
	return 15.5 * x4 * x2 - 40.14 * x4 * x + 31.96 * x4 - 6.868 * x2 * x + 0.4298 * x2 + 0.1191 * x - 0.00232;
}

vec3 agx(vec3 v)
{
	const mat3 inset = mat3(0.842479062253094, 0.0423282422610123, 0.0423756549057051,
		0.0784335999999992, 0.878468636469772, 0.0784336,
		0.0792237451477643, 0.0791661274605434, 0.879142973793104);
	const mat3 outset = mat3(1.19687900512017, -0.0528968517574562, -0.0529716355144438,
		-0.0980208811401368, 1.15190312990417, -0.0980434501171241,
		-0.0990297440797205, -0.0989611768448433, 1.15107367264116);
	const float minEv = -12.47393, maxEv = 4.026069;
	v = inset * max(v, vec3(1e-10));
	v = clamp(log2(v), minEv, maxEv);
	v = (v - minEv) / (maxEv - minEv);
	v = agxContrast(v);
	float l = dot(v, vec3(0.2126, 0.7152, 0.0722));
	v = l + (v - l) * 1.1;
	v = pow(max(v, vec3(0.0)), vec3(1.24));
	return outset * v;
}

float lumF(vec3 c) { return dot(c, vec3(0.2126, 0.7152, 0.0722)); }

void main()
{
	ivec2 pix = ivec2(gl_FragCoord.xy);
	ivec2 sz = textureSize(uHdr, 0) - 1;
	vec3 col = texelFetch(uHdr, pix, 0).rgb;
	// резкость (CAS): TAA и шумодав смягчают
	{
		vec3 a = texelFetch(uHdr, clamp(pix + ivec2(0, -1), ivec2(0), sz), 0).rgb;
		vec3 b = texelFetch(uHdr, clamp(pix + ivec2(-1, 0), ivec2(0), sz), 0).rgb;
		vec3 d = texelFetch(uHdr, clamp(pix + ivec2(1, 0), ivec2(0), sz), 0).rgb;
		vec3 e = texelFetch(uHdr, clamp(pix + ivec2(0, 1), ivec2(0), sz), 0).rgb;
		vec3 ca = a / (1.0 + a), cb = b / (1.0 + b), cc = col / (1.0 + col), cd = d / (1.0 + d), ce = e / (1.0 + e);
		vec3 mn = min(cc, min(min(ca, cb), min(cd, ce)));
		vec3 mx = max(cc, max(max(ca, cb), max(cd, ce)));
		vec3 amp = sqrt(clamp(min(mn, 1.0 - mx) / max(mx, vec3(1e-4)), 0.0, 1.0));
		vec3 w = -amp / 6.5;
		vec3 sharp = clamp((cc + (ca + cb + cd + ce) * w) / (1.0 + 4.0 * w), 0.0, 0.999);
		col = sharp / (1.0 - sharp);
	}
	// свечение: пирамида мипов, едва заметно
	vec3 bloom = vec3(0.0);
	float w = 0.0;
	for (int l = 1; l <= 6; l++)
	{
		float k = 1.0 / float(l);
		bloom += textureLod(uHdr, vUv, float(l)).rgb * k;
		w += k;
	}
	col = mix(col, bloom / w, 0.07);

	float e = uExposure > 0.0 ? uExposure : texelFetch(uExpTex, ivec2(0), 0).r;
	col *= e * 1.12;
	// ночью глаз видит палочками: тусклое почти без цвета и синеватое, огонь - в цвете
	if (uNight > 0.0)
	{
		float lp = lumF(col);
		// в цвете остаётся только яркое тёплое (огонь, факел); тусклая земля - нет
		float warm = clamp((col.r - col.b) / max(lp, 1e-4) * 0.8, 0.0, 1.0) * smoothstep(0.06, 0.35, lp);
		float rods = uNight * (1.0 - smoothstep(0.12, 0.8, lp)) * (1.0 - warm);
		col = mix(col, vec3(lp) * vec3(0.66, 0.86, 1.30), rods * 0.6);
	}
	vec2 q = vUv - 0.5;
	col *= 1.0 - 0.22 * dot(q, q) * 2.0;
	col = agx(col);
	// AgX гасит цвет: трава выходит серой. возвращаем насыщенность, светлое не трогаем
	float lc = lumF(col);
	col = mix(vec3(lc), col, 1.0 + 0.16 * (1.0 - smoothstep(0.55, 0.95, lc)) * (1.0 - uNight));
	outColor = vec4(clamp(col, 0.0, 1.0), 1.0);
}
)";
}
