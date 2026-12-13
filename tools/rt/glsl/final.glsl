#version 330 core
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
