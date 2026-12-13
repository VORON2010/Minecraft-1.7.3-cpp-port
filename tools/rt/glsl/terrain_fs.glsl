#version 120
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
