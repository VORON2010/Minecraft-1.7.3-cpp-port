#version 120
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
