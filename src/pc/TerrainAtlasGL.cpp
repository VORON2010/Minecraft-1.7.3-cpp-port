#define MC_NO_GL_WRAP
#include "OpenGL.h"

namespace
{
	GLuint terrainId = 0;
	float terrainScale = 1.0f;
	float appliedScale = 1.0f;
	bool dirty = false;
	GLenum activeUnit = GL_TEXTURE0;

	void applyScale(float s)
	{
		if (s == appliedScale && !dirty)
			return;
		GLint mode = GL_MODELVIEW;
		glGetIntegerv(GL_MATRIX_MODE, &mode);
		glMatrixMode(GL_TEXTURE);
		glLoadIdentity();
		if (s != 1.0f)
			glScalef(1.0f, s, 1.0f);
		glMatrixMode(static_cast<GLenum>(mode));
		appliedScale = s;
		dirty = false;
	}
}

void mcBindTexture(GLenum target, GLuint id)
{
	glBindTexture(target, id);
	if (target == GL_TEXTURE_2D && activeUnit == GL_TEXTURE0)
		applyScale(id != 0 && id == terrainId ? terrainScale : 1.0f);
}

void mcActiveTexture(GLenum unit)
{
	glActiveTexture(unit);
	activeUnit = unit;
}

namespace TerrainAtlas
{
	void setTexture(GLuint id, int width, int height)
	{
		terrainId = id;
		terrainScale = height > 0 ? static_cast<float>(width) / static_cast<float>(height) : 1.0f;
		dirty = true;
	}

	float vScale()
	{
		return terrainScale;
	}
}
