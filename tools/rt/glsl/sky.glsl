// небо вокруг камеры на кадр (Хиллер 2020): широта плотнее у горизонта, долгота от солнца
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
