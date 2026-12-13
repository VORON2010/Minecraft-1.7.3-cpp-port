#version 120
// дождь и снег поверх готового кадра (после трассировки), фиксированный конвейер игры
void main()
{
	gl_Position = ftransform();
	gl_TexCoord[0] = gl_TextureMatrix[0] * gl_MultiTexCoord0;
	gl_FrontColor = gl_Color;
}
