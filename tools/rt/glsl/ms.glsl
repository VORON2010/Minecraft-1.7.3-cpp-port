// многократное рассеяние (Хиллер 2020, 5.5): изотропный второй порядок и ряд 1 / (1 - f_ms)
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
