// карта пропускания атмосферы (Хиллер 2020): по высоте и углу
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
