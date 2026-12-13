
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
