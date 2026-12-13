#version 330 core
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
		sky = tintLum(sky, vec3(0.30, 0.52, 1.0), day * smoothstep(0.1, 0.7, up) * 0.35);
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
// p - точка (от блока камеры). вес источника по настоящему расстоянию до его центра,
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
	return sunLight() + vec3(1.0, 0.40, 0.22) * 0.16 * glow * (1.0 - uRain);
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
			vec2 ub = cb.xy / cb.w * 0.5 + 0.5;
			vec2 edge = smoothstep(0.0, 0.08, ub) * (1.0 - smoothstep(0.92, 1.0, ub));
			return vec4(toLin(texture(uOpaque, ub).rgb), edge.x * edge.y);
		}
		prev = q;
		t *= 1.17;
	}
	return vec4(0.0);
}

