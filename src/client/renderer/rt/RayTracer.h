#pragma once

// трассировка лучей поверх обычного рендера: мир рисуется в свою текстуру, потом один проход
// по экрану добавляет тени от солнца, отражения и блики на воде, лучи солнца и объёмные облака.
// блоки вокруг игрока лежат на видеокарте (RtShaders.h), обновляются только изменённые чанки.

#include <array>
#include <cstdint>
#include <vector>

class Minecraft;
class Level;

class RayTracer
{
public:
	static RayTracer &instance();

	/// включено в настройках и видеокарта умеет (GL 3.3), в верхнем мире.
	bool active(Minecraft &mc);

	/// перед очисткой кадра: мир дальше рисуется в текстуру.
	void beginScene(int width, int height);
	/// сразу после настройки камеры: запоминает матрицы.
	void captureCamera(double x, double y, double z);
	/// вокруг отрисовки чанков: шейдер, в котором трава и листва качаются.
	void beginTerrain();
	void endTerrain();
	/// непрозрачное нарисовано, дальше вода: запоминает кадр без неё.
	void captureOpaque();
	/// мир нарисован: проход трассировки в обычный кадровый буфер.
	void composite(Minecraft &mc, float a);

	/// блоки в этом прямоугольнике поменялись.
	void markDirty(int x0, int z0, int x1, int z1);

private:
	RayTracer() = default;

	bool init();
	void resize(int width, int height);
	void buildLut();
	void buildNoise();
	void updateVolume(Level &level, int camX, int camZ);
	void uploadColumn(Level &level, int cx, int cz);

	static constexpr int VOL_XZ = 256;
	static constexpr int VOL_Y = 128;
	static constexpr int SLOTS = VOL_XZ / 16;

	bool tried = false;
	bool ok = false;

	unsigned int program = 0;
	unsigned int finalProgram = 0;
	unsigned int terrainProgram = 0;
	unsigned int opaqueFbo = 0, opaqueColor = 0, opaqueDepth = 0;
	unsigned int hdrFbo = 0, hdrTex = 0;
	unsigned int vao = 0;
	unsigned int fbo = 0;
	unsigned int colorTex = 0;
	unsigned int depthTex = 0;
	unsigned int voxTex = 0;
	unsigned int lutTex = 0;
	unsigned int noiseTex = 0;
	int width = 0, height = 0;

	// какой чанк лежит в каждой ячейке тома и надо ли его залить заново
	struct Slot
	{
		int cx = 0, cz = 0;
		bool filled = false;
		bool dirty = true;
	};
	std::array<Slot, SLOTS * SLOTS> slots;
	Level *volumeLevel = nullptr;
	std::vector<std::uint8_t> column;

	float invProj[16] = {}, invView[16] = {}, viewProj[16] = {};
	int camBlock[3] = {};
	float camFrac[3] = {};
	int frame = 0;
	bool sceneBound = false;
};
