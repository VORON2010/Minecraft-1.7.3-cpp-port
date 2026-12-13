// сглаживание по времени (TAA): камера каждый кадр сдвинута на долю пикселя, история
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
