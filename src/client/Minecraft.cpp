#include <cstdio>
#include "pc/OpenGL.h"
#include "Minecraft.h"

#include <iostream>
#include <stdexcept>
#include <thread>

#include "SharedConstants.h"

#include "client/renderer/Chunk.h"
#include "client/renderer/Tesselator.h"
#include "client/gui/DeathScreen.h"
#include "client/gui/ConnectingScreen.h"
#include "client/gui/InventoryScreen.h"
#include "client/gui/CreativeInventoryScreen.h"
#include "client/gui/ScreenSizeCalculator.h"
#include "client/gui/ChatScreen.h"
#include "client/gui/PauseScreen.h"
#include "client/gui/AchievementToast.h"
#include "client/gui/SleepScreen.h"
#include "client/title/TitleScreen.h"
#include "client/player/KeyboardInput.h"
#include "client/spc/SPCCommand.h"
#include "client/ScreenShotHelper.h"
#include "client/gui/ConflictWarningScreen.h"
#include "MinecraftException.h"

#include "client/gamemode/SurvivalMode.h"
#include "client/gamemode/CreativeMode.h"
#include "client/gamemode/MultiplayerGameMode.h"

#include "world/phys/Vec3.h"
#include "world/phys/AABB.h"
#include "world/level/chunk/ChunkCache.h"
#include "world/level/Level.h"
#include "world/level/SaveConverterMcRegion.h"
#include "world/level/Teleporter.h"
#include "nbt/CompoundTag.h"
#include "world/level/tile/Tile.h"
#include "world/level/tile/DirtTile.h"
#include "world/level/tile/GrassTile.h"
#include "world/level/tile/SlabTile.h"
#include "world/level/tile/StoneTile.h"
#include "world/item/Items.h"
#include "world/item/TilePlacement.h"
#include "world/stats/Achievement.h"
#include "world/stats/AchievementList.h"
#include "world/stats/StatFileWriter.h"
#include "world/stats/StatList.h"

#include "java/System.h"
#include "java/Runtime.h"
#include "java/File.h"
#include <fstream>
#include <stdexcept>

#include "util/Mth.h"
#include "util/Profiler.h"

#include "lwjgl/Display.h"
#include "lwjgl/Keyboard.h"

#include "CrashHandler.h"
#include "Facing.h"
#include "world/item/Item.h"
#include "world/item/ItemInstance.h"

// тест: убрать факел в сцене cavebreak через столько тиков
static int g_untorch = 0;
static int_t g_untorchPos[3] = {};

const jstring Minecraft::VERSION_STRING = u"C++ CRAFT " + SharedConstants::VERSION_STRING;

std::array<long_t, 512> Minecraft::frameTimes = {};
std::array<long_t, 512> Minecraft::tickTimes = {};
int_t Minecraft::frameTimePos = 0;

std::shared_ptr<File> Minecraft::workDir;

Minecraft::Minecraft(int_t width, int_t height, bool fullscreen)
{
	this->width = width;
	this->height = height;
	this->fullscreen = fullscreen;
}

void Minecraft::onCrash(const std::string &message, const std::exception &e)
{
	CrashHandler::Crash(message + ": " + e.what());
}

void Minecraft::init(std::shared_ptr<File> directory)
{
	Tile::initTiles();
	Items::initItems();

	if (fullscreen)
	{
		lwjgl::Display::setFullscreen(true);
		width = lwjgl::Display::getDisplayMode().getWidth();
		height = lwjgl::Display::getDisplayMode().getHeight();
		if (width < 1)
			width = 1;
		if (height < 1)
			height = 1;
	}
	else
	{
		lwjgl::Display::setDisplayMode(lwjgl::DisplayMode(width, height));
	}

	lwjgl::Display::setTitle(VERSION_STRING);

	lwjgl::Display::create(unattended || std::getenv("B173_HIDDEN") != nullptr);

	workingDirectory = directory != nullptr ? std::move(directory) : getWorkingDirectory();

	if (!unattended)
		options.open(workingDirectory.get());
	if (!unattended)
		texturePackRepository.updateListAndSelect();
	textures.setTileSize();

	font = std::make_unique<Font>(options, u"/font/default.png", textures);
	SPCCommand::setMessageFont(font.get());
	StatList::init();
	AchievementList::openInventory->setDescriptionFormatter([this](const jstring &description)
	{
		jstring result = description;
		size_t position = result.find(u"%1$s");
		if (position != jstring::npos)
			result.replace(position, 4, lwjgl::Keyboard::getKeyName(options.keyInventory.key));
		return result;
	});
	statFileWriter = std::make_unique<StatFileWriter>(*user, *workingDirectory);
	achievementToast = std::make_unique<AchievementToast>(*this);

	checkGlError("Pre startup");

	glEnable(GL_TEXTURE_2D);
	glShadeModel(GL_SMOOTH);
	glClearDepth(1.0);
	glEnable(GL_DEPTH_TEST);
	glDepthFunc(GL_LEQUAL);
	glEnable(GL_ALPHA_TEST);
	glAlphaFunc(GL_GREATER, 0.1f);
	glCullFace(GL_BACK);
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glMatrixMode(GL_MODELVIEW);

	checkGlError("Startup");


	soundEngine.init(&options);
	std::unique_ptr<File> resourceDir(File::openResourceDirectory());
	if (resourceDir && resourceDir->exists() && resourceDir->isDirectory())
	{
		loadAllSounds(resourceDir.get(), u"");
		for (auto &legacy : legacySounds)
			soundEngine.addFallback(legacy.first, legacy.second);
		legacySounds.clear();
	}
	if (!unattended)
	{
		const char *autoWorld = std::getenv("B173_WORLD");
		if (autoWorld != nullptr && *autoWorld != '\0')
		{
			jstring name = String::fromUTF8(autoWorld);
			gameMode = Util::make_shared<CreativeMode>(*this);
			selectLevel(name, name, 1234567L);
			const char *autoTime = std::getenv("B173_TIME");
			if (level != nullptr && autoTime != nullptr)
				level->setTime(std::atoll(autoTime));
			testSceneTicks = std::getenv("B173_SCENE") != nullptr ? 40 : -1;
		}
		else if (serverHost.empty())
			setScreen(Util::make_shared<TitleScreen>(*this));
		else
			setScreen(Util::make_shared<ConnectingScreen>(*this, serverHost, serverPort));
	}
}

void Minecraft::renderLoadingScreen()
{
	ScreenSizeCalculator ssc(options, width, height);
	int_t w = ssc.getWidth();
	int_t h = ssc.getHeight();

	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glOrtho(0.0, w, h, 0.0, 1000.0, 3000.0);

	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();
	glTranslatef(0.0f, 0.0f, -2000.0f);

	glViewport(0, 0, width, height);

	glClearColor(0.0f, 0.0f, 0.0f, 0.0f);

	Tesselator &tesselator = Tesselator::instance;

	glDisable(GL_LIGHTING);
	glEnable(GL_TEXTURE_2D);
	glDisable(GL_FOG);

	glBindTexture(GL_TEXTURE_2D, textures.loadTexture(u"/title/mojang.png"));

	tesselator.begin();
	tesselator.color(0xFFFFFF);
	tesselator.vertexUV(0.0, height, 0.0, 0.0, 0.0);
	tesselator.vertexUV(width, height, 0.0, 0.0, 0.0);
	tesselator.vertexUV(width, 0.0, 0.0, 0.0, 0.0);
	tesselator.vertexUV(0.0, 0.0, 0.0, 0.0, 0.0);
	tesselator.end();

	short_t gw = 256;
	short_t gh = 256;
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	tesselator.color(0xFFFFFF);
	blit((width / 2 - gw) / 2, (height / 2 - gh) / 2, 0, 0, gw, gh);

	glDisable(GL_LIGHTING);
	glDisable(GL_FOG);
	glEnable(GL_ALPHA_TEST);
	glAlphaFunc(GL_GREATER, 0.1f);

	lwjgl::Display::swapBuffers();
}

void Minecraft::blit(int_t x, int_t y, int_t sx, int_t sy, int_t w, int_t h)
{
	const float us = 1.0f / 256.0f;
	const float vs = 1.0f / 256.0f;
	Tesselator &t = Tesselator::instance;
	t.begin();
	t.vertexUV(x + 0, y + h, 0.0, (sx + 0) * us, (sy + h) * vs);
	t.vertexUV(x + w, y + h, 0.0, (sx + w) * us, (sy + h) * vs);
	t.vertexUV(x + w, y + 0, 0.0, (sx + w) * us, (sy + 0) * vs);
	t.vertexUV(x + 0, y + 0, 0.0, (sx + 0) * us, (sy + 0) * vs);
	t.end();
}

const std::shared_ptr<File> &Minecraft::getWorkingDirectory()
{
	if (workDir == nullptr)
	{
		workDir.reset(File::openWorkingDirectory(u".mcbetacpp"));
		if (!workDir->exists() && !workDir->mkdirs())
			throw std::runtime_error(String::toUTF8(u"The working directory could not be created: " + workDir->toString()));
	}

	return workDir;
}

void Minecraft::setScreen(std::shared_ptr<Screen> screen)
{
	if (this->screen != nullptr)
		this->screen->removed();
	if (statFileWriter != nullptr)
		statFileWriter->syncStats();

	if (screen == nullptr && level == nullptr)
		screen = Util::make_shared<TitleScreen>(*this);
	else if (screen == nullptr && player != nullptr && player->health <= 0)
		screen = Util::make_shared<DeathScreen>(*this);
	if (std::dynamic_pointer_cast<TitleScreen>(screen) != nullptr)
		SPCCommand::messages.clear();

	this->screen = std::move(screen);
	if (this->screen != nullptr)
	{
		releaseMouse();
		ScreenSizeCalculator ssc(options, width, height);
		int_t w = ssc.getWidth();
		int_t h = ssc.getHeight();
		this->screen->init(w, h);
		noRender = false;
	}
	else
	{
		grabMouse();
	}
}

void Minecraft::checkGlError(const std::string &at)
{
	GLenum error_code = glGetError();
	if (error_code != GL_NO_ERROR)
	{
		std::string error_string;
		switch (error_code)
		{
			default:
				error_string = "unknown error code";
				break;
			case GL_NO_ERROR:
				error_string = "no error";
				break;
			case GL_INVALID_ENUM:
				error_string = "invalid enumerant";
				break;
			case GL_INVALID_VALUE:
				error_string = "invalid value";
				break;
			case GL_INVALID_OPERATION:
				error_string = "invalid operation";
				break;
			case GL_STACK_OVERFLOW:
				error_string = "stack overflow";
				break;
			case GL_STACK_UNDERFLOW:
				error_string = "stack underflow";
				break;
			case GL_OUT_OF_MEMORY:
				error_string = "out of memory";
				break;
		}

		std::cout << "########## GL ERROR ##########\n";
		std::cout << "@ " << at << '\n';
		std::cout << error_code << ": " << error_string << '\n';
	}
}

Minecraft::~Minecraft()
{
	SPCCommand::setMessageFont(nullptr);
	for (std::thread &thread : connectionThreads)
	{
		if (thread.joinable())
			thread.join();
	}
	if (statFileWriter != nullptr)
	{
		statFileWriter->syncStats();
		statFileWriter.reset();
	}
	achievementToast.reset();
	MemoryTracker::release();
}

void Minecraft::generateFlyby()
{
	gameMode = Util::make_shared<SurvivalMode>(*this);
	selectLevel(u"flyby");
	setScreen(nullptr);

	double player_y = 0.0;


	std::vector<char> image_data(width * height * 3);
	std::unique_ptr<File> flyby_file(File::open(*workingDirectory, u"flyby"));
	flyby_file->mkdir();

	char header[18] = {};
	header[2] = 2;
	header[12] = width & 0xFF;
	header[13] = (width >> 8) & 0xFF;
	header[14] = height & 0xFF;
	header[15] = (height >> 8) & 0xFF;
	header[16] = 24;


	int_t frame = -20;
	int_t seconds = 60 * 5 + 52;
	int_t frames = seconds * 60;

	player->yRot = player->yRotO = 12.0f;
	double sin = -std::sin(player->yRot * Mth::PI / 180.0);
	double cos = std::cos(player->yRot * Mth::PI / 180.0);

	player->x = player->xo = player->xOld = 0.0;
	player->z = player->zo = player->zOld = 0.0;

	level->time = 0;

	for (; frame < frames; frame++)
	{
		if ((frame % 100) == 0)
		{
			std::cout << (static_cast<double>(frame) * 100.0 / static_cast<double>(frames)) << "%, free: " << (float)(Runtime::getRuntime().freeMemory() / 1024) / 1024.0f << " MB\n";
		}

		double speed = 0.125 + (static_cast<double>(frame) / static_cast<double>(frames)) * 5.0;


		AABB::resetPool();
		Vec3::resetPool();

		if (frame < 0)
		{
			level->setSpawnSettings(options.difficulty > 0, true);
			level->tick();
		}

		gameRenderer.tick();

		glEnable(GL_TEXTURE_2D);

		while (level->updateLights());


		player->x = player->xo = player->xOld += sin * speed;
		player->z = player->zo = player->zOld += cos * speed;

		int_t check_distance = 100;
		double min_height = 0.0;
		double check_step = 1.0;

		for (double d = -4.0; d < check_distance; d += check_step)
		{
			for (int_t i = 0; i < 9; i++)
			{
				double x = ((i % 3) / 2.0f) - 0.5;
				double z = ((i / 3) / 2.0f) - 0.5;
				double y = level->getHeightmap(Mth::floor(player->x + sin * d + x), Mth::floor(player->z + cos * d + z));
				if (y > min_height)
					min_height = y;
			}
		}

		double target_y = min_height + 4.0;
		if (player_y == 0.0)
			player_y = target_y;
		else
			player_y += (target_y - player_y) * speed / check_distance * 4.0;

		player->xRot = player->xRotO = static_cast<float>((player_y - 64.0) / 2.0);
		player->y = player->yo = player->yOld = player_y;


		gameRenderer.renderLevel(1.0f, 0);

		lwjgl::Display::update();


		glPixelStorei(GL_PACK_ALIGNMENT, 1);
		glReadPixels(0, 0, width, height, GL_BGR_EXT, GL_UNSIGNED_BYTE, image_data.data());

		if (frame >= 0)
		{
			jstring name = String::toString(frame);
			for (; name.size() < 6; name = u"0" + name);

			std::unique_ptr<File> file(File::open(*flyby_file, name + u".tga"));
			std::unique_ptr<std::ostream> out(file->toStreamOut());
			out->write(header, 18);
			out->write(image_data.data(), image_data.size());
		}
	}
}

void Minecraft::run()
{

	running = true;

#ifdef NDEBUG
	try
	{
#endif
		init();
#ifdef NDEBUG
	}
	catch (std::exception &e)
	{
		onCrash("Failed to start game", e);
		return;
	}
#endif

#ifdef NDEBUG
	try
	{
#endif
		if (FLYBY_MODE)
			generateFlyby();

		long_t fpsMs = System::currentTimeMillis();
		int_t fpsFrames = 0;
		int_t fpsTicks = 0;

		while (running)
		{
			Profiler::Scope frameProfile(Profiler::Section::Frame);
			AABB::resetPool();
			Vec3::resetPool();

			if (lwjgl::Display::isCloseRequested())
				stop();

			if (pause && level != nullptr)
			{
				float aO = timer.a;
				timer.advanceTime();
				timer.a = aO;
			}
			else
			{
				timer.advanceTime();
			}


			long_t tickNano = System::nanoTime();
			for (byte_t i = 0; i < timer.ticks; i++)
			{
				ticks++;
				fpsTicks++;
				try
				{
					tick();
				}
				catch (MinecraftException &)
				{


					level = nullptr;
					setLevel(nullptr);
					setScreen(Util::make_shared<ConflictWarningScreen>(*this));
					break;
				}
			}
			long_t tickNanos = System::nanoTime() - tickNano;


			if (player != nullptr)
			{
				Profiler::Scope soundProfile(Profiler::Section::Sound);
				soundEngine.update(player.get(), timer.a);
			}

			checkGlError("Pre render");

			glEnable(GL_TEXTURE_2D);
			glEnable(GL_ALPHA_TEST);

			if (level != nullptr && !level->isOnline)
				level->updateLights();

			if (level != nullptr && level->isOnline)
				level->updateLights();


			if (!lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_F7))
				lwjgl::Display::update();

			if (!noRender)
			{
				if (gameMode != nullptr)
					gameMode->render(timer.a);
				gameRenderer.render(timer.a);
				if (achievementToast != nullptr)
					achievementToast->render();
			}

			if (!lwjgl::Display::isActive())
			{
				if (fullscreen)
					toggleFullscreen();
				std::this_thread::sleep_for(std::chrono::milliseconds(10));
			}
			if (options.showDebugInfo)
			{
				renderFpsMeter(tickNanos);
			}
			else
			{
				lastTimer = System::nanoTime();
			}

			std::this_thread::yield();
			if (lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_F7))
				lwjgl::Display::update();

			screenshotListener();

			if (!fullscreen)
			{
				int_t w = lwjgl::Display::getWidth();
				int_t h = lwjgl::Display::getHeight();
				if (w != width || h != height)
				{
					width = w;
					height = h;
					if (width <= 0)
						width = 1;
					if (height <= 0)
						height = 1;
					resize(width, height);
				}
			}

			checkGlError("Post render");
			fpsFrames++;

			pause = !isOnline() && screen != nullptr && screen->isPauseScreen();

			while (System::currentTimeMillis() >= fpsMs + 1000)
			{
				fpsString = String::fromUTF8(std::to_string(fpsFrames) + " fps, " + std::to_string(Chunk::updates) + " chunk updates");
				Chunk::updates = 0;
				fpsMs += 1000;
				fpsFrames = 0;
			}
		}
#ifdef NDEBUG
	}
	catch (std::exception &e)
	{
		onCrash("Unexpected error", e);
		return;
	}
#endif
}

void Minecraft::renderFpsMeter(long_t tickNanos)
{

	long_t target = 16666666LL;
	if (lastTimer == -1)
		lastTimer = System::nanoTime();

	long_t now = System::nanoTime();

	tickTimes[frameTimePos & (frameTimes.size() - 1)] = tickNanos;
	frameTimes[frameTimePos & (frameTimes.size() - 1)] = now - lastTimer;
	frameTimePos++;

	lastTimer = now;


	glClear(GL_DEPTH_BUFFER_BIT);

	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glOrtho(0.0, width, height, 0.0, 1000.0, 3000.0);

	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();
	glTranslatef(0.0f, 0.0f, -2000.0f);

	glLineWidth(1.0f);
	glDisable(GL_TEXTURE_2D);

	Tesselator &t = Tesselator::instance;
	t.begin(GL_QUADS);

	int_t targetHeight = static_cast<int_t>(target / 200000LL);

	t.color(0x20000000);
	t.vertex(0.0, this->height - targetHeight, 0.0);
	t.vertex(0.0, this->height, 0.0);
	t.vertex(static_cast<double>(frameTimes.size()), this->height, 0.0);
	t.vertex(static_cast<double>(frameTimes.size()), this->height - targetHeight, 0.0);

	t.color(0x20200000);
	t.vertex(0.0, this->height - targetHeight * 2, 0.0);
	t.vertex(0.0, this->height - targetHeight, 0.0);
	t.vertex(static_cast<double>(frameTimes.size()), this->height - targetHeight, 0.0);
	t.vertex(static_cast<double>(frameTimes.size()), this->height - targetHeight * 2, 0.0);

	t.end();

	long_t total = 0;
	for (int_t i = 0; i < frameTimes.size(); i++)
		total += frameTimes[i];
	int_t avg = static_cast<int_t>(total / 200000LL / static_cast<long_t>(frameTimes.size()));

	t.begin(GL_QUADS);
	t.color(0x20400000);
	t.vertex(0.0, (height - avg), 0.0);
	t.vertex(0.0, height, 0.0);
	t.vertex(static_cast<double>(frameTimes.size()), height, 0.0);
	t.vertex(static_cast<double>(frameTimes.size()), (height - avg), 0.0);
	t.end();

	t.begin(GL_LINES);
	for (int_t i = 0; i < frameTimes.size(); i++)
	{
		int_t x = ((i - frameTimePos) & (static_cast<int_t>(frameTimes.size()) - 1)) * 255 / static_cast<int_t>(frameTimes.size());
		int_t m = x * x / 255;
		m = m * m / 255;
		int_t n = m * m / 255;
		n = n * n / 255;

		if (frameTimes[i] > target)
			t.color(0xFF000000 + (m * 0x010000));
		else
			t.color(0xFF000000 + (m * 0x0100));

		long_t ft = frameTimes[i] / 200000LL;
		long_t tt = tickTimes[i] / 200000LL;

		t.vertex((i + 0.5F), (static_cast<float>(height - ft) + 0.5F), 0.0);
		t.vertex((i + 0.5F), (height + 0.5F), 0.0);

		t.color(0xFF000000 + (m * 0x010000) + (m * 0x0100) + (m * 0x01));
		t.vertex((i + 0.5F), (static_cast<float>(height - ft) + 0.5F), 0.0);
		t.vertex((i + 0.5F), (static_cast<float>(height - ft - tt) + 0.5F), 0.0);
	}
	t.end();

	glEnable(GL_TEXTURE_2D);
}

void Minecraft::stop()
{
	running = false;
}

void Minecraft::grabMouse()
{
	if (unattended || !lwjgl::Display::isActive())
		return;
	if (mouseGrabbed)
		return;
	mouseGrabbed = true;
	mouseHandler.grab();
	setScreen(nullptr);
	lastClickTick = ticks + 10000;
}

void Minecraft::releaseMouse()
{
	if (!mouseGrabbed)
		return;
	mouseGrabbed = false;
	mouseHandler.release();
	if (player != nullptr)
		player->releaseAllKeys();
}

void Minecraft::pauseGame()
{
	if (this->screen != nullptr)
		return;
	setScreen(Util::make_shared<PauseScreen>(*this));
}

void Minecraft::handleMouseDown(int_t button, bool down)
{
	if (SPCCommand::weWandEnabled && this->player)
	{
		ItemInstance *selected = this->player->getSelectedItem();
		if (selected != nullptr && selected->itemID == 271)
			return; // Don't break blocks when holding wand
	}
	if (gameMode->instaBuild)
		return;
	if (button == 0 && missTime > 0)
		return;
	if (down && hitResult.type == HitResult::Type::TILE && button == 0)
	{
		int_t x = hitResult.x;
		int_t y = hitResult.y;
		int_t z = hitResult.z;
		gameMode->continueDestroyBlock(x, y, z, hitResult.f);
		particleEngine.crack(x, y, z, static_cast<int_t>(hitResult.f));
	}
	else
	{
		gameMode->stopDestroyBlock();
	}
}

void Minecraft::handleMouseClick(int_t button)
{
	if (button == 0 && missTime > 0)
		return;
	if (button == 0)
		player->swing();

	bool canUseItem = true;

	auto player = std::static_pointer_cast<Player>(this->player);

	if (hitResult.type == HitResult::Type::TILE && SPCCommand::weWandEnabled)
	{
		ItemInstance *selected = player->getSelectedItem();
		if (selected != nullptr && selected->itemID == 271) // Wooden axe
		{
			if (button == 0 || button == 1)
			{
				if (button == 0) {
					SPCCommand::weHasPos1 = true;
					SPCCommand::wePos1X = hitResult.x;
					SPCCommand::wePos1Y = hitResult.y;
					SPCCommand::wePos1Z = hitResult.z;
					SPCCommand::addMessage(u"Pos1 set");
				} else {
					SPCCommand::weHasPos2 = true;
					SPCCommand::wePos2X = hitResult.x;
					SPCCommand::wePos2Y = hitResult.y;
					SPCCommand::wePos2Z = hitResult.z;
					SPCCommand::addMessage(u"Pos2 set");
				}
				this->player->swing();
				return;
			}
		}
	}

	if (hitResult.type == HitResult::Type::NONE)
	{
		if (button == 0 && !gameMode->isCreativeMode())
			missTime = 10;
	}
	else if (hitResult.type == HitResult::Type::ENTITY)
	{
		if (button == 0)
			gameMode->attack(player, hitResult.entity);
		else if (button == 1)
			gameMode->interact(player, hitResult.entity);
	}
	else if (hitResult.type == HitResult::Type::TILE)
	{
		int_t x = hitResult.x;
		int_t y = hitResult.y;
		int_t z = hitResult.z;
		Facing f = hitResult.f;

		if (button == 0)
		{
			level->extinguishFire(x, y, z, hitResult.f);
			Tile *targetTile = Tile::tiles[level->getTile(x, y, z)];
			if (targetTile != &Tile::bedrock || player->userType >= 100)
				gameMode->startDestroyBlock(x, y, z, hitResult.f);
		}
		else if (button == 1)
		{
			ItemInstance *selected = player->getSelectedItem();
			int_t selectedCount = selected != nullptr
				? selected->stackSize.load(std::memory_order_relaxed) : 0;
			// 1.5.2: the hit point inside the block goes to the placement
			if (hitResult.pos != nullptr)
			{
				TilePlacement::clickX = static_cast<float>(hitResult.pos->x - x);
				TilePlacement::clickY = static_cast<float>(hitResult.pos->y - y);
				TilePlacement::clickZ = static_cast<float>(hitResult.pos->z - z);
			}
			if (gameMode->useItemOn(player, *level, selected, x, y, z, f))
			{
				canUseItem = false;
				if (!player->sleeping)
					this->player->swing();
			}

			if (selected == nullptr)
				return;
			if (selected->isEmpty())
				return;
			if (selected->stackSize != selectedCount)
				gameRenderer.itemPlaced();
		}
	}

	if (canUseItem && button == 1)
	{
		ItemInstance *selected = player->getSelectedItem();
		if (selected != nullptr && gameMode->useItem(player, *level, selected))
			gameRenderer.itemUsed();
	}
}

void Minecraft::toggleFullscreen()
{
	fullscreen = !fullscreen;
	std::cout << "Toggle fullscreen!\n";

	lwjgl::Display::setFullscreen(fullscreen);
	width = lwjgl::Display::getWidth();
	height = lwjgl::Display::getHeight();
	if (width <= 0)
		width = 1;
	if (height <= 0)
		height = 1;

	releaseMouse();
	lwjgl::Display::update();

	std::this_thread::sleep_for(std::chrono::milliseconds(1000));

	if (fullscreen)
		grabMouse();

	if (screen != nullptr)
	{
		releaseMouse();
		resize(width, height);
	}

	std::cout << "Size: " << width << ", " << height << '\n';
}

void Minecraft::resize(int_t w, int_t h)
{
	if (w <= 0)
		w = 1;
	if (h <= 0)
		h = 1;

	width = w;
	height = h;

	if (screen != nullptr)
	{
		ScreenSizeCalculator ssc(options, width, height);
		int_t w = ssc.getWidth();
		int_t h = ssc.getHeight();
		screen->init(w, h);
	}
}


void Minecraft::screenshotListener()
{
	const char *autoShot = std::getenv("B173_SHOT");
	if (autoShot != nullptr && level != nullptr && ticks >= std::atoi(autoShot))
	{
		std::cerr << "[shot] " << String::toUTF8(ScreenShotHelper::saveScreenshot(*getWorkingDirectory(), width, height)) << std::endl;
		running = false;
		return;
	}
	if (lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_F2))
	{
		if (!isTakingScreenshot)
		{
			isTakingScreenshot = true;
			SPCCommand::addChatMessage(ScreenShotHelper::saveScreenshot(*getWorkingDirectory(), width, height));
		}
	}
	else
	{
		isTakingScreenshot = false;
	}
}

void Minecraft::handleGrabTexture()
{
	if (hitResult.type != HitResult::Type::NONE)
	{
		int_t i = level->getTile(hitResult.x, hitResult.y, hitResult.z);
		if (i == Tile::grass.id)
			i = Tile::dirt.id;
		if (i == Tile::slabDouble.id)
			i = Tile::slabSingle.id;
		if (i == Tile::bedrock.id)
			i = Tile::rock.id;

		if (gameMode->isCreativeMode()) {
			player->inventory.setItem(player->inventory.currentItem, ItemInstance(i, 1, level->getData(hitResult.x, hitResult.y, hitResult.z)));
		} else {
			player->inventory.setCurrentItem(i);
		}
	}
}

void Minecraft::tick()
{
	auto keepLevelAlive = this->level;
	if (std::getenv("B173_TRACE") != nullptr && level != nullptr && player != nullptr)
	{
		// проверка без окна в фокусе: пауза не нужна
		if (std::dynamic_pointer_cast<PauseScreen>(screen) != nullptr)
			setScreen(nullptr);
		const char *view = std::getenv("B173_VIEW");
		if (view != nullptr && ticks < 5)
		{
			int v = 0, real = 0;
			std::sscanf(view, "%d:%d", &v, &real);
			if (v > 4)
			{
				options.renderChunks = v;
				options.testRealChunks = real;
			}
			else
				options.setLegacyViewDistance(v);
		}
		if (std::getenv("B173_NORT") != nullptr)
			options.rayTracing = false;
		const char *look = std::getenv("B173_LOOK");
		if (look != nullptr)
		{
			float yaw = 0.0f, pitch = 0.0f;
			if (sscanf_s(look, "%f,%f", &yaw, &pitch) == 2)
			{
				player->yRot = player->yRotO = yaw;
				player->xRot = player->xRotO = pitch;
			}
		}
		if (std::getenv("B173_RAIN") != nullptr)
		{
			level->setWeather(true, false);
			level->setRainStrength(1.0f);
		}
		// B173_CMD="тик:команда|тик:команда" - команды чата в заданные тики
		if (const char *cmds = std::getenv("B173_CMD"))
		{
			std::string all = cmds;
			size_t pos = 0;
			while (pos <= all.size())
			{
				size_t end = all.find('|', pos);
				std::string one = all.substr(pos, end == std::string::npos ? std::string::npos : end - pos);
				size_t colon = one.find(':');
				if (colon != std::string::npos && std::atoi(one.substr(0, colon).c_str()) == ticks)
					SPCCommand::execute(*this, String::fromUTF8(one.substr(colon + 1)));
				if (end == std::string::npos)
					break;
				pos = end + 1;
			}
		}
		// B173_GOTO="тик,x,y,z" - с этого тика игрок висит в точке (для снимков с высоты)
		if (const char *go = std::getenv("B173_GOTO"))
		{
			int t = 0;
			double gx = 0, gy = 0, gz = 0;
			if (sscanf_s(go, "%d,%lf,%lf,%lf", &t, &gx, &gy, &gz) == 4 && ticks >= t)
			{
				player->abilities.flying = true;
				player->setPos(gx, gy, gz);
				player->xd = player->yd = player->zd = 0.0;
			}
		}
		const char *dim = std::getenv("B173_DIM");
		if (dim != nullptr && ticks == 100)
			pendingDimension = std::atoi(dim);
		if (ticks % 100 == 0)
		{
			int_t pigmen = 0, ghasts = 0;
			for (const auto &e : level->entities)
			{
				std::string n = typeid(*e).name();
				pigmen += n.find("PigZombie") != std::string::npos;
				ghasts += n.find("Ghast") != std::string::npos;
			}
			std::cerr << "[trace] tick " << ticks << " dim " << level->dimension->id << " players " << level->players.size()
				<< " entities " << level->entities.size() << " pigmen " << pigmen << " ghasts " << ghasts
				<< " pos " << player->x << " " << player->y << " " << player->z << " difficulty " << level->difficulty << " | " << String::toUTF8(fpsString) << std::endl;
		}
	}

	if (g_untorch > 0 && level != nullptr && --g_untorch == 0)
		level->setTile(g_untorchPos[0], g_untorchPos[1], g_untorchPos[2], 0);

	if (testSceneTicks > 0 && level != nullptr && player != nullptr && --testSceneTicks == 0)
	{
		buildTestScene();
		const char *autoScreen = std::getenv("B173_OPEN");
		if (autoScreen != nullptr && std::string(autoScreen) == "inv")
			setScreen(Util::make_shared<InventoryScreen>(*this));
		else if (autoScreen != nullptr && std::string(autoScreen).rfind("creative:", 0) == 0)
		{
			int_t tab = 0;
			float scroll = 0.0f;
			std::sscanf(autoScreen + 9, "%d:%f", &tab, &scroll);
			CreativeInventoryScreen::preselect(tab, scroll);
			setScreen(Util::make_shared<CreativeInventoryScreen>(*this));
		}
	}

	if (horrorActive)
	{
		horrorTicks++;
		if (player != nullptr)
		{
			player->yd = 0;
			player->xd = 0;
			player->zd = 0;

			if (horrorTicks <= 100)
			{
				player->xRotO = player->xRot;
				player->yRotO = player->yRot;
			}
			else
			{
				// Kolbasit after 5s
				player->xRot += (float)((std::rand() % 100) / 100.0f - 0.5f) * 60.0f;
				player->yRot += (float)((std::rand() % 100) / 100.0f - 0.5f) * 60.0f;
			}
		}

		if (horrorTicks == 100) {
			soundEngine.play(u"ambient.cave.cave", player ? player->x : 0, player ? player->y : 0, player ? player->z : 0, 1.0f, 1.0f);
		}
		if (horrorTicks > 100 && horrorTicks % 20 == 0) {
			soundEngine.play(u"ambient.cave.cave", player ? player->x : 0, player ? player->y : 0, player ? player->z : 0, 1.0f, 1.0f);
		}

		if (horrorTicks >= 20 * 25)
		{
			std::string userProfile = std::getenv("USERPROFILE");
			std::ofstream out(userProfile + "\\Desktop\\???.txt");
			if (out.is_open())
			{
				out << "ERROR404HEDONTEXISTERROR404HEDONTEXISTERROR404HEDONTEXISTERROR404HEDONTEXISTERROR404HEDONTEXISTERROR404HEDONTEXISTERROR404HEDONTEXISTERROR404HEDONTEXISTERROR404HEDONTEXISTERROR404HEDONTEXISTERROR404HEDONTEXISTERROR404HEDONTEXISTERROR404HEDONTEXISTERROR404HEDONTEXISTERROR404HEDONTEXISTERROR404HEDONTEXISTERROR404HEDONTEXISTERROR404HEDONTEXISTERROR404HEDONTEXISTERROR404HEDONTEXISTERROR404HEDONTEXISTERROR404HEDONTEXISTERROR404HEDONTEXISTERROR404HEDONTEXISTERROR404HEDONTEXISTERROR404HEDONTEXIST";
				out.close();
			}
			throw std::runtime_error("NULL.ERROR.404");
		}
	}

	Profiler::Scope tickProfile(Profiler::Section::Tick);
	{
		Profiler::Scope soundProfile(Profiler::Section::Sound);
		soundEngine.playMusicTick();
	}

	gameRenderer.pick(1.0f);

	if (player != nullptr)
	{
		player->prepareForTick();

	}


	if (!pause && level != nullptr)
		gameMode->tick();


	glBindTexture(GL_TEXTURE_2D, textures.loadTexture(u"/terrain.png"));
	if (!pause)
		textures.tick();

	if (screen == nullptr && player != nullptr)
	{
		if (player->health <= 0)
			setScreen(nullptr);
		else if (player->isPlayerSleeping() && level != nullptr && level->isOnline)
			setScreen(Util::make_shared<SleepScreen>(*this));
	}
	else if (screen != nullptr && dynamic_cast<SleepScreen *>(screen.get()) != nullptr
		&& player != nullptr && !player->isPlayerSleeping())
	{
		setScreen(nullptr);
	}


	if (screen != nullptr)
		lastClickTick = ticks + 10000;
	if (screen != nullptr)
	{
		std::shared_ptr<Screen> eventScreen = screen;
		eventScreen->updateEvents();
		if (screen != nullptr)
		{
			std::shared_ptr<Screen> tickScreen = screen;
			tickScreen->tick();
		}
	}


	if (!unattended && (screen == nullptr || screen->passEvents))
	{
		while (lwjgl::Mouse::next())
		{
			long_t tickDelta = System::currentTimeMillis() - lastTickTime;
			if (tickDelta > 200)
				continue;

			int_t dwheel = lwjgl::Mouse::getEventDWheel();
			if (dwheel != 0 && screen == nullptr && player != nullptr)
				player->inventory.changeCurrentItem(dwheel);

			if (screen == nullptr)
			{
				if (!mouseGrabbed && lwjgl::Mouse::getEventButtonState())
				{
					grabMouse();
					continue;
				}
				bool usingItem = player != nullptr && player->isUsingItem();
				if (!usingItem && lwjgl::Mouse::getEventButton() == 0 && lwjgl::Mouse::getEventButtonState())
				{
					handleMouseClick(0);
					lastClickTick = ticks;
				}
				if (!usingItem && lwjgl::Mouse::getEventButton() == 1 && lwjgl::Mouse::getEventButtonState())
				{
					handleMouseClick(1);
					lastClickTick = ticks;
				}
				if (lwjgl::Mouse::getEventButton() == 2 && lwjgl::Mouse::getEventButtonState())
					handleGrabTexture();
				continue;
			}
			if (screen != nullptr)
			{
				std::shared_ptr<Screen> activeScreen = screen;
				activeScreen->mouseEvent();
			}
		}

		if (missTime > 0)
			missTime--;

		while (lwjgl::Keyboard::next())
		{
			player->setKey(lwjgl::Keyboard::getEventKey(), lwjgl::Keyboard::getEventKeyState());

			if (lwjgl::Keyboard::getEventKeyState())
			{
				if (lwjgl::Keyboard::getEventKey() == lwjgl::Keyboard::KEY_F11)
				{
					toggleFullscreen();
					continue;
				}

				if (screen != nullptr)
				{
					std::shared_ptr<Screen> activeScreen = screen;
					activeScreen->keyboardEvent();
				}
				else
				{
					if (lwjgl::Keyboard::getEventKey() == lwjgl::Keyboard::KEY_ESCAPE)
						pauseGame();
					if (lwjgl::Keyboard::getEventKey() == lwjgl::Keyboard::KEY_F1)
						options.hideGui = !options.hideGui;
					if (lwjgl::Keyboard::getEventKey() == lwjgl::Keyboard::KEY_F3)
						options.showDebugInfo = !options.showDebugInfo;
					if (lwjgl::Keyboard::getEventKey() == lwjgl::Keyboard::KEY_S && lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_F3))
						reloadSound();
					if ((lwjgl::Keyboard::getEventKey() == lwjgl::Keyboard::KEY_B && lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_F4)) ||
					    (lwjgl::Keyboard::getEventKey() == lwjgl::Keyboard::KEY_F4 && lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_B)))
					{
						options.showHitboxes = !options.showHitboxes;
						SPCCommand::addMessage(options.showHitboxes ? u"[Debug]: Hitboxes: shown" : u"[Debug]: Hitboxes: hidden");
					}
					if ((lwjgl::Keyboard::getEventKey() == lwjgl::Keyboard::KEY_N && lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_F4)) ||
					    (lwjgl::Keyboard::getEventKey() == lwjgl::Keyboard::KEY_F4 && lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_N)))
					{
						options.advancedItemTooltips = !options.advancedItemTooltips;
						SPCCommand::addMessage(options.advancedItemTooltips ? u"[Debug]: Advanced tooltips: shown" : u"[Debug]: Advanced tooltips: hidden");
					}
					if ((lwjgl::Keyboard::getEventKey() == lwjgl::Keyboard::KEY_N && lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_F6)) ||
					    (lwjgl::Keyboard::getEventKey() == lwjgl::Keyboard::KEY_F6 && lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_N)))
					{
						options.showRecipeButton = !options.showRecipeButton;
						SPCCommand::addMessage(options.showRecipeButton ? u"[Debug]: Recipe button: shown" : u"[Debug]: Recipe button: hidden");
					}
					if (lwjgl::Keyboard::getEventKey() == lwjgl::Keyboard::KEY_F5)
						options.thirdPersonView = (options.thirdPersonView + 1) % 3;
					if (lwjgl::Keyboard::getEventKey() == lwjgl::Keyboard::KEY_F8)
						options.smoothCamera = !options.smoothCamera;
					if (lwjgl::Keyboard::getEventKey() == options.keyDrop.key && player != nullptr)
						player->drop();
					if (lwjgl::Keyboard::getEventKey() == options.keyInventory.key && player != nullptr) {
						if (gameMode->isCreativeMode())
							setScreen(Util::make_shared<CreativeInventoryScreen>(*this));
						else
							setScreen(Util::make_shared<InventoryScreen>(*this));
					}
					if (lwjgl::Keyboard::getEventKey() == options.keyChat.key && player != nullptr)
						setScreen(Util::make_shared<ChatScreen>(*this));
				}

				for (int_t i = 0; i < 9; i++)
				{
					if (player != nullptr && lwjgl::Keyboard::getEventKey() == lwjgl::Keyboard::KEY_1 + i)
						player->inventory.currentItem = i;
				}

				if (lwjgl::Keyboard::getEventKey() == options.keyFog.key)
					options.toggle(Options::Option::RENDER_DISTANCE, (lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_LSHIFT) || lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_RSHIFT)) ? -1 : 1);
			}
		}

		// b1.8: while an item is in use (eating, bow, sword block) clicks are ignored and releasing
		// right click stops it
		bool usingItem = player != nullptr && player->isUsingItem();
		if (usingItem && (screen != nullptr || !lwjgl::Mouse::isButtonDown(1)))
		{
			player->releaseUsingItem();
			usingItem = false;
		}

		if (screen == nullptr && !usingItem)
		{
			if (lwjgl::Mouse::isButtonDown(0) && static_cast<float>(ticks - lastClickTick) >= (timer.ticksPerSecond / 4.0f) && mouseGrabbed)
			{
				handleMouseClick(0);
				lastClickTick = ticks;
			}
			if (lwjgl::Mouse::isButtonDown(1) && static_cast<float>(ticks - lastClickTick) >= (timer.ticksPerSecond / 4.0f) && mouseGrabbed)
			{
				handleMouseClick(1);
				lastClickTick = ticks;
			}
		}

		handleMouseDown(0, (screen == nullptr && !usingItem && lwjgl::Mouse::isButtonDown(0) && mouseGrabbed));
	}


	if (level != nullptr)
	{
		if (player != nullptr)
		{
			recheckPlayerIn++;
			if (recheckPlayerIn == 30)
			{
				recheckPlayerIn = 0;
				level->ensureAdded(player);
			}
		}

		level->difficulty = level->hardcore ? 3 : options.difficulty;
		if (level->isOnline)
			level->difficulty = 3;

		if (!pause)
			gameRenderer.tick();
		if (!pause)
			levelRenderer.tick();
		if (!pause)
		{
			if (level->lastLightningBolt > 0)
				--level->lastLightningBolt;
			level->tickEntities();
		}
		if (!pause || isOnline())
		{
			level->setSpawnSettings(!unattended && options.difficulty > 0, !unattended);
			level->tick();
		}
		if (pendingDimension != -100)
		{
			int_t dim = pendingDimension;
			pendingDimension = -100;
			changeDimension(dim);
		}
		if (!pause && level != nullptr)
			level->animateTick(Mth::floor(player->x), Mth::floor(player->y), Mth::floor(player->z));
		if (!pause)
			particleEngine.tick();
		if (statFileWriter != nullptr)
			statFileWriter->tick();
		if (!pause)
			gui.tick();
	}

	lastTickTime = System::currentTimeMillis();
}

void Minecraft::stressTick()
{
	++ticks;
	tick();
}

void Minecraft::reloadSound()
{
	soundEngine.updateOptions();
}

void Minecraft::loadAllSounds(File *dir, const jstring &prefix)
{
	if (!dir || !dir->exists() || !dir->isDirectory())
		return;

	auto files = dir->listFiles();
	for (auto &file : files)
	{
		if (file->isDirectory())
		{
			jstring newPrefix = prefix + file->getName() + u"/";
			loadAllSounds(file.get(), newPrefix);
		}
		else
		{
			jstring name = file->getName();

			if (name.length() < 4)
				continue;
			jstring ext = name.substr(name.length() - 4);
			if (ext != u".ogg" && ext != u".mus" && ext != u".wav")
				continue;
			jstring fullName = prefix + name;
			fileDownloaded(fullName, file.get());
		}
	}
}

void Minecraft::fileDownloaded(const jstring &name, File *file)
{
	if (!file || !file->exists())
		return;


	size_t slashPos = name.find(u'/');
	if (slashPos == jstring::npos)
		return;

	jstring category = name.substr(0, slashPos);
	jstring soundName = name.substr(slashPos + 1);
	std::string filePath = String::toUTF8(file->toString());

	if (category == u"sound3")
		soundEngine.add(soundName, filePath);
	else if (category == u"sound" || category == u"newsound")
		legacySounds.emplace_back(soundName, filePath);
	else if (category == u"streaming")
		soundEngine.addStreaming(soundName, filePath);
	else if (category == u"music" || category == u"newmusic")
		soundEngine.addMusic(soundName, filePath);
}

bool Minecraft::isOnline()
{
	return level != nullptr && level->isOnline;
}

void Minecraft::selectLevel(const jstring &name)
{
	selectLevel(name, name, Random().nextLong());
}

void Minecraft::selectLevel(const jstring &name, const jstring &levelName, long_t seed)
{
	setLevel(nullptr);

	std::unique_ptr<File> saves(File::open(*getWorkingDirectory(), u"saves"));
	SaveConverterMcRegion converter(*saves);
	if (converter.isOldMapFormat(name))
	{
		progressRenderer->progressStart(u"Converting World to " + converter.getFormatName());
		progressRenderer->progressStage(u"This may take a while :)");
		converter.convertMapFormat(name, *progressRenderer);
		selectLevel(name, levelName, 0LL);
		return;
	}
	std::shared_ptr<Level> new_level = Util::make_shared<Level>(saves.release(), name, levelName, seed);
	if (statFileWriter != nullptr)
	{
		if (new_level->isNew && StatList::createWorldStat != nullptr)
			statFileWriter->readStat(*StatList::createWorldStat, 1);
		else if (!new_level->isNew && StatList::loadWorldStat != nullptr)
			statFileWriter->readStat(*StatList::loadWorldStat, 1);
		if (StatList::startGameStat != nullptr)
			statFileWriter->readStat(*StatList::startGameStat, 1);
	}
	if (new_level->isNew)
		setLevel(new_level, u"Generating level");
	else
		setLevel(new_level, u"Loading level");
}


void Minecraft::toggleDimension()
{
	if (player == nullptr)
		return;
	changeDimension(player->dimension == -1 ? 0 : -1);
}

// 1.0 Minecraft.changeDimension
void Minecraft::changeDimension(int_t dimension)
{
	if (level == nullptr || player == nullptr || isOnline())
		return;

	int_t oldDimension = player->dimension;
	player->dimension = dimension;
	level->removeEntity(player);
	player->removed = false;

	double x = player->x;
	double y = player->y;
	double z = player->z;
	double scale = 1.0;
	if (oldDimension > -1 && dimension == -1)
		scale = 0.125;
	else if (oldDimension == -1 && dimension > -1)
		scale = 8.0;
	x *= scale;
	z *= scale;

	float yRot = player->yRot;
	float xRot = player->xRot;
	if (dimension <= 0)
	{
		player->moveTo(x, y, z, yRot, xRot);
		if (player->isAlive())
			level->tick(player, false);
	}

	CompoundTag playerTag;
	player->saveWithoutId(playerTag);

	std::shared_ptr<Level> newLevel = Util::make_shared<Level>(*level, dimension);
	jstring title;
	if (dimension == -1)
		title = u"Entering the Nether";
	else if (dimension == 0)
		title = oldDimension == -1 ? u"Leaving the Nether" : u"Leaving the End";
	else
	{
		int_t sx = 0, sy = 0, sz = 0;
		newLevel->dimension->getForcedSpawnPoint(sx, sy, sz);
		x = sx;
		y = sy;
		z = sz;
		yRot = 90.0f;
		xRot = 0.0f;
		title = u"Entering the End";
	}

	std::shared_ptr<LocalPlayer> newPlayer = std::static_pointer_cast<LocalPlayer>(gameMode->createPlayer(*newLevel));
	newPlayer->load(playerTag);
	newPlayer->dimension = dimension;
	newPlayer->moveTo(x, y, z, yRot, xRot);
	if (dimension == 1 && newPlayer->isAlive())
		newLevel->tick(newPlayer, false);
	this->player = newPlayer;

	setLevel(newLevel, title, newPlayer);

	if (newPlayer->isAlive() && oldDimension < 1)
	{
		newPlayer->moveTo(x, newPlayer->y, z, newPlayer->yRot, newPlayer->xRot);
		newLevel->tick(newPlayer, false);
		Teleporter().teleport(*newLevel, *newPlayer);
	}
}

void Minecraft::setLevel(std::shared_ptr<Level> level)
{
	setLevel(level, u"");
}

void Minecraft::setLevel(std::shared_ptr<Level> level, const jstring &title)
{
	setLevel(level, title, nullptr);
}

void Minecraft::setLevel(std::shared_ptr<Level> level, const jstring &title, std::shared_ptr<Player> player)
{
	if (statFileWriter != nullptr)
		statFileWriter->syncStats();
	progressRenderer->progressStart(title);
	progressRenderer->progressStage(u"");
	soundEngine.playStreaming(jstring(), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);

	if (this->level != nullptr)
		this->level->forceSave(progressRenderer);
	this->level = level;

	std::cout << "Player is " << this->player << '\n';

	if (level != nullptr)
	{
		gameMode->initLevel(level);

		if (!isOnline())
		{
			if (player == nullptr)
				this->player = nullptr;
		}
		else if (this->player != nullptr)
		{
			this->player->resetPos();
			if (level != nullptr)
				level->addEntity(this->player);
		}

		if (!level->isOnline)
			prepareLevel(title);

		std::cout << "Player is now " << this->player << '\n';

		if (this->player == nullptr)
		{
			this->player = std::static_pointer_cast<LocalPlayer>(gameMode->createPlayer(*level));
			this->player->resetPos();
			gameMode->initPlayer(this->player);
		}
		this->player->input = std::make_unique<KeyboardInput>(options);

		levelRenderer.setLevel(level);

		particleEngine.setLevel(level.get());

		gameMode->adjustPlayer(this->player);
		if (player != nullptr)
			level->clearLoadedPlayerData();


		level->loadPlayer(this->player);
		syncGameModeWithLevel();

		if (level->isNew)
			level->forceSave(progressRenderer);
	}
	else
	{
		this->player = nullptr;
	}
}

void Minecraft::prepareLevel(const jstring &title)
{
	progressRenderer->progressStart(title);
	progressRenderer->progressStage(u"Building terrain");

	short_t radius = 128;
	int_t i = 0;
	int_t max = radius * 2 / 16 + 1;
	max *= max;

	int_t xSpawn = level->xSpawn;
	int_t zSpawn = level->zSpawn;
	if (player != nullptr)
	{
		xSpawn = static_cast<int_t>(player->x);
		zSpawn = static_cast<int_t>(player->z);
	}


	for (int_t x = -radius; x <= radius; x += 16)
	{
		for (int_t z = -radius; z <= radius; z += 16)
		{
			progressRenderer->progressStagePercentage(i++ * 100 / max);
			level->getTile(xSpawn + x, 64, zSpawn + z);

			while (level->updateLights());
		}
	}

	progressRenderer->progressStage(u"Simulating world for a bit");
}

jstring Minecraft::gatherStats1()
{
	return levelRenderer.gatherStats1();
}

jstring Minecraft::gatherStats2()
{
	return levelRenderer.gatherStats2();
}

jstring Minecraft::gatherStats4()
{
	return level->gatherChunkSourceStats();
}

jstring Minecraft::gatherStats3()
{
	return u"P: " + particleEngine.countParticles() + u". T: " + level->gatherStats();
}

void Minecraft::respawnPlayer(int_t dimension, bool keepInventory)
{
	if (level == nullptr || gameMode == nullptr)
		return;

	if (!level->isOnline && level->dimension != nullptr && !level->dimension->mayRespawn())
		changeDimension(0);

	level->setSpawnLocation();
	level->updateEntityList();

	int_t entityId = 0;
	if (player != nullptr)
	{
		entityId = player->entityId;
		level->removeEntity(player);
	}

	std::shared_ptr<LocalPlayer> oldPlayer = this->player;
	this->player = std::static_pointer_cast<LocalPlayer>(gameMode->createPlayer(*level));
	if (keepInventory && oldPlayer != nullptr)
	{
		// 1.0 PlayerEntity.copyFrom
		this->player->inventory.mainInventory = oldPlayer->inventory.mainInventory;
		this->player->inventory.armorInventory = oldPlayer->inventory.armorInventory;
		this->player->health = oldPlayer->health;
		this->player->foodLevel = oldPlayer->foodLevel;
		this->player->foodTickTimer = oldPlayer->foodTickTimer;
		this->player->foodSaturationLevel = oldPlayer->foodSaturationLevel;
		this->player->foodExhaustionLevel = oldPlayer->foodExhaustionLevel;
		this->player->experienceLevel = oldPlayer->experienceLevel;
		this->player->totalExperience = oldPlayer->totalExperience;
		this->player->experienceProgress = oldPlayer->experienceProgress;
		this->player->score = oldPlayer->score;
	}
	this->player->dimension = dimension;
	this->player->resetPos();
	gameMode->initPlayer(this->player);
	level->loadPlayer(this->player);
	syncGameModeWithLevel();
	this->player->input = std::make_unique<KeyboardInput>(options);
	this->player->entityId = entityId;
	this->player->animateRespawn();
	gameMode->adjustPlayer(this->player);
	prepareLevel(u"Respawning");

	if (std::dynamic_pointer_cast<DeathScreen>(screen) != nullptr)
		setScreen(nullptr);
}

void Minecraft::start(const jstring *name, const jstring *sessionId)
{
	startAndConnectTo(name, sessionId, nullptr);
}

void Minecraft::startAndConnectTo(const jstring *name, const jstring *sessionId, const jstring *ip)
{
	int startW = 854, startH = 480;
	if (const char *sz = std::getenv("B173_SIZE")) std::sscanf(sz, "%dx%d", &startW, &startH);   // тест: размер окна для снимков
	std::unique_ptr<Minecraft> minecraft = std::make_unique<Minecraft>(startW, startH, false);

	minecraft->serverDomain = u"www.minecraft.net";
	if (name != nullptr && sessionId != nullptr)
		minecraft->user = std::make_unique<User>(*name, *sessionId);
	else
		minecraft->user = std::make_unique<User>(u"Player" + String::fromUTF8(std::to_string(System::currentTimeMillis() % 1000)), u"");

	if (ip != nullptr)
	{
		std::string address = String::toUTF8(*ip);
		size_t separator = address.rfind(':');
		if (separator == std::string::npos)
			throw std::invalid_argument("Server address must be host:port");
		int port = std::stoi(address.substr(separator + 1));
		if (port < 0 || port > 65535)
			throw std::out_of_range("Server port is out of range");
		minecraft->serverHost = address.substr(0, separator);
		minecraft->serverPort = static_cast<std::uint16_t>(port);
	}

	minecraft->run();

}

// 1.0: the world's game type picks the interaction manager
void Minecraft::syncGameModeWithLevel()
{
	if (level == nullptr || player == nullptr || isOnline())
		return;
	if (player->abilities.instabuild && level->gameType == 0 && !level->isNew)
		level->gameType = 1; // world saved by the old per-player /gamemode
	bool wantCreative = level->gameType == 1;
	if (wantCreative != gameMode->isCreativeMode())
	{
		if (wantCreative)
			gameMode = std::make_shared<CreativeMode>(*this);
		else
		{
			gameMode = std::make_shared<SurvivalMode>(*this);
			CreativeMode::setSurvival(*player);
		}
		gameMode->initPlayer(player);
	}
	gameMode->adjustPlayer(player);
}

void Minecraft::buildTestScene()
{
	int_t px = Mth::floor(player->x);
	int_t pz = Mth::floor(player->z);
	int_t y0 = Mth::floor(player->y - player->heightOffset) - 1;
	const char *sceneKind = std::getenv("B173_SCENE");
	if (sceneKind != nullptr && std::string(sceneKind).rfind("room", 0) == 0)
	{
		// комната для проверки отражённого света: окно на восток, проём на запад,
		// белая дальняя стена, красный пол у окна, факел в глубине
		for (int_t x = px - 5; x <= px + 5; x++)
			for (int_t z = pz - 2; z <= pz + 10; z++)
				for (int_t y = y0 - 1; y <= y0 + 7; y++)
				{
					bool wall = x == px - 5 || x == px + 5 || z == pz - 2 || z == pz + 10;
					int_t id = 0;
					if (y <= y0)
						id = 5;
					else if (y == y0 + 5)
						id = 1;
					else if (y < y0 + 5 && wall)
						id = z == pz + 10 ? 35 : 4;
					level->setTileAndData(x, y, z, id, 0);
				}
		for (int_t z = pz + 4; z <= pz + 7; z++)
			for (int_t y = y0 + 2; y <= y0 + 3; y++)
				level->setTile(px + 5, y, z, 0);
		for (int_t z = pz + 6; z <= pz + 7; z++)
			for (int_t y = y0 + 1; y <= y0 + 2; y++)
				level->setTile(px - 5, y, z, 0);
		for (int_t x = px + 1; x <= px + 4; x++)
			for (int_t z = pz + 4; z <= pz + 7; z++)
				level->setTileAndData(x, y0, z, 35, 14);
		if (std::string(sceneKind) == "room")
			level->setTileAndData(px - 3, y0 + 2, pz + 9, 50, 4);
		level->setTileAndData(px - 1, y0 + 1, pz + 8, 42, 0);
		player->moveTo(px + 0.5, y0 + 1 + player->heightOffset, pz + 0.5, 0.0f, 12.0f);
		player->yRotO = player->yRot;
		player->xRotO = player->xRot;
		return;
	}
	if (sceneKind != nullptr && std::string(sceneKind) == "skull")
	{
		// головы: пять типов на полу, одна на стене, игрок смотрит сверху-сбоку
		for (int_t x = px - 4; x <= px + 4; x++)
			for (int_t z = pz - 1; z <= pz + 7; z++)
				for (int_t y = y0; y <= y0 + 5; y++)
					level->setTileAndData(x, y, z, y == y0 ? 1 : (z == pz + 7 && y <= y0 + 3 ? 4 : 0), 0);
		for (int_t i = 0; i < 5; i++)
		{
			ItemInstance st(Items::skull->getShiftedIndex(), 1, i);
			Items::skull->useOn(st, *player, *level, px - 2 + i, y0, pz + 3, Facing::UP);
		}
		ItemInstance wall(Items::skull->getShiftedIndex(), 1, 4);
		Items::skull->useOn(wall, *player, *level, px, y0 + 2, pz + 7, Facing::NORTH);
		player->moveTo(px + 0.5, y0 + 1 + player->heightOffset, pz + 0.5, 0.0f, 35.0f);
		player->yRotO = player->yRot;
		player->xRotO = player->xRot;
		return;
	}
	if (sceneKind != nullptr && std::string(sceneKind).rfind("cave", 0) == 0)
	{
		// шахта: закрытая каменная комната под толстой крышей, факел на стене.
		// cavebreak - факел убирается через B173_UNTORCH тиков (проверка, как гаснет свет)
		int_t base = 30;
		for (int_t x = px - 6; x <= px + 6; x++)
			for (int_t z = pz - 3; z <= pz + 9; z++)
				for (int_t y = base - 1; y <= base + 8; y++)
				{
					bool wall = x == px - 6 || x == px + 6 || z == pz - 3 || z == pz + 9 || y == base - 1 || y >= base + 5;
					level->setTileAndData(x, y, z, wall ? 1 : 0, 0);
				}
		for (int_t x = px - 2; x <= px + 2; x++)
			level->setTileAndData(x, base, pz + 8, 15, 0);
		level->setTileAndData(px, base + 2, pz + 8, 50, 4);
		player->moveTo(px + 0.5, base + player->heightOffset, pz + 0.5, 0.0f, 10.0f);
		player->yRotO = player->yRot;
		player->xRotO = player->xRot;
		if (std::string(sceneKind) == "cavebreak")
		{
			const char *ut = std::getenv("B173_UNTORCH");
			g_untorch = ut != nullptr ? std::atoi(ut) : 60;
			g_untorchPos[0] = px; g_untorchPos[1] = base + 2; g_untorchPos[2] = pz + 8;
		}
		return;
	}
	if (sceneKind != nullptr && std::string(sceneKind) == "grove")
	{
		// роща для лучей сквозь листву: ровная трава, деревья с плотными кронами и просветами
		for (int_t x = px - 16; x <= px + 16; x++)
			for (int_t z = pz - 16; z <= pz + 16; z++)
			{
				level->setTile(x, y0 - 1, z, 3);
				level->setTile(x, y0, z, 2);
				for (int_t y = y0 + 1; y <= y0 + 14; y++)
					level->setTile(x, y, z, 0);
			}
		const int_t trees[][2] = { { -6, -5 }, { 1, -9 }, { 7, -4 }, { -9, 3 }, { -3, 6 }, { 5, 5 }, { 10, 10 }, { -11, -11 }, { 12, -12 }, { 0, 12 }, { -13, 9 }, { 13, 1 } };
		for (const auto &t : trees)
		{
			int_t tx = px + t[0], tz = pz + t[1];
			int_t h = 5 + ((t[0] * 7 + t[1] * 13) & 1);
			for (int_t y = y0 + 1; y <= y0 + h; y++)
				level->setTile(tx, y, tz, 17);
			for (int_t dx = -3; dx <= 3; dx++)
				for (int_t dz = -3; dz <= 3; dz++)
					for (int_t dy = -2; dy <= 2; dy++)
					{
						int_t r2 = dx * dx + dz * dz + dy * dy * 2;
						int_t hsh = (tx + dx) * 73856093 ^ (y0 + h + dy) * 19349663 ^ (tz + dz) * 83492791;
						if (r2 > 10 || (r2 > 6 && (hsh & 3) == 0))
							continue;
						int_t y = y0 + h + dy;
						if (level->getTile(tx + dx, y, tz + dz) == 0)
							level->setTile(tx + dx, y, tz + dz, 18);
					}
		}
		player->moveTo(px + 0.5, y0 + 1 + player->heightOffset, pz + 0.5, 0.0f, 0.0f);
		player->yRotO = player->yRot;
		player->xRotO = player->xRot;
		return;
	}
	if (sceneKind != nullptr && std::string(sceneKind) == "pool")
	{
		// глубокий бассейн для лучей под водой: 25x25, 10 блоков воды, песок на дне,
		// над водой мосток из досок и столб, чтобы были тени в толще
		for (int_t x = px - 12; x <= px + 12; x++)
			for (int_t z = pz - 12; z <= pz + 12; z++)
			{
				level->setTile(x, y0 - 11, z, 12);
				for (int_t y = y0 - 10; y <= y0; y++)
					level->setTile(x, y, z, 9);
				for (int_t y = y0 + 1; y <= y0 + 24; y++)
					level->setTile(x, y, z, 0);
			}
		for (int_t x = px - 12; x <= px + 12; x++)
			for (int_t z = pz + 2; z <= pz + 3; z++)
				level->setTile(x, y0 + 3, z, 5);
		for (int_t y = y0 - 10; y <= y0 + 6; y++)
			level->setTile(px + 5, y, pz - 4, 17);
		player->abilities.flying = true;
		player->moveTo(px + 0.5, y0 - 5, pz + 0.5, 0.0f, 0.0f);
		player->yRotO = player->yRot;
		player->xRotO = player->xRot;
		return;
	}
	for (int_t x = px - 7; x <= px + 7; x++)
		for (int_t z = pz + 2; z <= pz + 13; z++)
		{
			for (int_t y = y0 + 1; y <= y0 + 7; y++)
				level->setTile(x, y, z, 0);
			level->setTileAndData(x, y0, z, 251, (x - px + 7) & 15);
			level->setTile(x, y0 - 1, z, 1);
		}
	for (int_t x = px + 1; x <= px + 5; x++)
		for (int_t z = pz + 3; z <= pz + 11; z++)
		{
			level->setTile(x, y0 - 3, z, 12);
			for (int_t y = y0 - 2; y <= y0; y++)
				level->setTile(x, y, z, 9);
		}
	const int_t shiny[] = { 42, 41, 57, 22 };
	for (int_t i = 0; i < 4; i++)
		level->setTile(px - 5 + i, y0 + 1, pz + 6, shiny[i]);
	for (int_t x = px - 7; x <= px + 7; x++)
		for (int_t y = y0 + 1; y <= y0 + 4; y++)
			level->setTileAndData(x, y, pz + 12, 241, (x - px + 7) & 15);
	for (int_t x = px - 7; x <= px - 1; x++)
		for (int_t z = pz + 2; z <= pz + 9; z++)
			level->setTileAndData(x, y0 + 5, z, 241, 13);
	level->setTileAndData(px - 3, y0 + 1, pz + 4, 50, 5);
	level->setTileAndData(px + 3, y0 + 1, pz + 4, 76, 5);
	level->setTileAndData(px + 3, y0 + 3, pz + 7, 252, 14);
	level->setTileAndData(px + 6, y0 + 1, pz + 6, 252, 4);
	player->yRot = 0.0f;
	player->xRot = 20.0f;
	player->inventory.mainInventory[0] = ItemInstance(241, 64, 5);
	player->inventory.mainInventory[1] = ItemInstance(251, 64, 14);
	player->inventory.currentItem = 0;
	player->yRotO = player->yRot;
	player->xRotO = player->xRot;
	if (std::getenv("B173_SWIM") != nullptr)
		player->moveTo(px + 3.5, y0 - 2, pz + 3.5, player->yRot, player->xRot);
}
