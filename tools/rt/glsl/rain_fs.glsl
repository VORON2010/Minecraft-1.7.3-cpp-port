#version 120
uniform sampler2D uTex;
uniform sampler2D uDepth;
uniform vec2 uTexel;
void main()
{
	// глубина сцены своя (кадр рисовался в текстуру): за блоками струй нет
	if (gl_FragCoord.z > texture2D(uDepth, gl_FragCoord.xy * uTexel).r)
		discard;
	vec4 t = texture2D(uTex, gl_TexCoord[0].xy) * gl_Color;
	// капли в воздухе почти бесцветные: синий оттенок текстуры убран
	float l = dot(t.rgb, vec3(0.299, 0.587, 0.114));
	// струи светлее фона и прозрачные: тёмными их делал свет игры (gl_Color)
	float tex = dot(texture2D(uTex, gl_TexCoord[0].xy).rgb, vec3(0.333));
	float lit = max(max(gl_Color.r, gl_Color.g), gl_Color.b);
	vec3 c = vec3(0.80, 0.84, 0.90) * mix(0.75, 1.0, tex) * mix(0.35, 1.0, lit);
	gl_FragColor = vec4(c, t.a * 0.30);
}
