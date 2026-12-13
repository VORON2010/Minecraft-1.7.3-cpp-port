// непрямой свет в точке: 5x5 соседей половинного разрешения, только с той же поверхности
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
				float f = (float(i) + vjit) / float(VS);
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
