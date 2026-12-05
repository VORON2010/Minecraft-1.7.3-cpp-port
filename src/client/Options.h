#pragma once

#include <string>
#include <array>

#include "java/Type.h"
#include "java/File.h"

#include "lwjgl/Keyboard.h"

class Minecraft;

class KeyMapping
{
public:
	jstring name;
	int_t key;

	KeyMapping(const jstring &name, int_t key)
	{
		this->name = name;
		this->key = key;
	}
};

class Options
{
public:
	struct Option
	{
	private:
		Option() = delete;

	public:
		struct Element
		{
			bool isProgress;
			bool isBoolean;
			const char16_t *captionId;
			int_t id;
		};

		friend class Options;

	public:
		static Element MUSIC;
		static Element SOUND;
		static Element INVERT_MOUSE;
		static Element SENSITIVITY;
		static Element RENDER_DISTANCE;
		static Element VIEW_BOBBING;
		static Element ANAGLYPH;
		static Element LIMIT_FRAMERATE;
		static Element GUI_SCALE;
		static Element AMBIENT_OCCLUSION;
		static Element ADVANCED_OPENGL;
		static Element DIFFICULTY;
		static Element GRAPHICS;
		static Element RAY_TRACING;
		// 1.5.2 GameOptions.Option
		static Element FOV;
		static Element GAMMA;
		static Element RENDER_CLOUDS;
		static Element PARTICLES;
		static Element CHAT_VISIBILITY;
		static Element CHAT_COLOR;
		static Element CHAT_LINKS;
		static Element CHAT_OPACITY;
		static Element CHAT_LINKS_PROMPT;
		static Element USE_SERVER_TEXTURES;
		static Element SNOOPER_ENABLED;
		static Element USE_FULLSCREEN;
		static Element ENABLE_VSYNC;
		static Element SHOW_CAPE;
		static Element TOUCHSCREEN;
		static Element CHAT_SCALE;
		static Element CHAT_WIDTH;
		static Element CHAT_HEIGHT_FOCUSED;
		static Element CHAT_HEIGHT_UNFOCUSED;

		static constexpr Element *values[33] = {
			&MUSIC, &SOUND, &INVERT_MOUSE, &SENSITIVITY, &FOV, &GAMMA, &RENDER_DISTANCE, &VIEW_BOBBING, &ANAGLYPH, &ADVANCED_OPENGL,
			&LIMIT_FRAMERATE, &DIFFICULTY, &GRAPHICS, &AMBIENT_OCCLUSION, &GUI_SCALE, &RENDER_CLOUDS, &PARTICLES,
			&CHAT_VISIBILITY, &CHAT_COLOR, &CHAT_LINKS, &CHAT_OPACITY, &CHAT_LINKS_PROMPT, &USE_SERVER_TEXTURES, &SNOOPER_ENABLED,
			&USE_FULLSCREEN, &ENABLE_VSYNC, &SHOW_CAPE, &TOUCHSCREEN, &CHAT_SCALE, &CHAT_WIDTH, &CHAT_HEIGHT_FOCUSED, &CHAT_HEIGHT_UNFOCUSED,
			&RAY_TRACING
		};

		static Element *byId(int_t id);
	};

private:
	static const char16_t *RENDER_DISTANCE_NAMES[5];
	static const char16_t *LIMIT_FRAMERATE_NAMES[3];
	static const char16_t *GUI_SCALE_NAMES[4];
	static const char16_t *DIFFICULTY_NAMES[4];
	static const char16_t *CHAT_VISIBILITY_NAMES[3];
	static const char16_t *PARTICLE_NAMES[3];
	static const char16_t *AMBIENT_OCCLUSION_NAMES[3];

public:
	float music = 1.0f;
	float sound = 1.0f;

	float mouseSensitivity = 0.5f;
	bool invertYMouse = false;

	int_t viewDistance = 0;    // old 5-step setting, only read from old options.txt
	int_t renderChunks = 16;   // slider value, 4..64
	static constexpr int_t MIN_RENDER_CHUNKS = 4;
	static constexpr int_t MAX_RENDER_CHUNKS = 64;
	static constexpr int_t ENGINE_RENDER_CHUNKS = 64;  // the render grid is allocated for this many
	int_t testRealChunks = 0;  // test runs (B173_VIEW=far:real) keep the real chunks few
	int_t renderRadius() const
	{
		int_t cap = testRealChunks > 0 ? testRealChunks : ENGINE_RENDER_CHUNKS;
		return renderChunks < cap ? renderChunks : cap;
	}
	void setLegacyViewDistance(int_t v);
	bool bobView = true;
	bool anaglyph3d = false;
	int_t limitFramerate = 1;
	int_t guiScale = 0;
	int_t ambientOcclusion = 2;  // 1.5.2: off, minimum, maximum
	bool advancedOpengl = false;
	bool fancyGraphics = true;
	bool rayTracing = true;

	// 1.5.2
	float fov = 0.0f;
	float gamma = 0.0f;
	bool renderClouds = true;
	int_t particles = 0;
	int_t chatVisibility = 0;
	bool chatColors = true;
	bool chatLinks = true;
	bool chatLinksPrompt = true;
	float chatOpacity = 1.0f;
	bool serverTextures = true;
	bool snooperEnabled = true;
	bool fullscreen = false;
	bool vsync = true;
	bool hideServerAddress = false;
	bool pauseOnUnfocus = true;
	bool showCape = true;
	bool touchscreen = false;
	int_t overrideWidth = 0;
	int_t overrideHeight = 0;
	bool itemInHandTooltips = true;
	float chatScale = 1.0f;
	float chatWidth = 1.0f;
	float unfocusedChatHeight = 0.44366196f;
	float focusedChatHeight = 1.0f;
	jstring language = u"en_US";

	bool shouldRenderClouds() const { return renderClouds && renderChunks >= 8; }
	static int_t chatWidthPx(float value);
	static int_t chatHeightPx(float value);

	jstring skin = u"Default";

	KeyMapping keyUp = KeyMapping(u"key.forward", lwjgl::Keyboard::KEY_W);
	KeyMapping keyLeft = KeyMapping(u"key.left", lwjgl::Keyboard::KEY_A);
	KeyMapping keyDown = KeyMapping(u"key.back", lwjgl::Keyboard::KEY_S);
	KeyMapping keyRight = KeyMapping(u"key.right", lwjgl::Keyboard::KEY_D);
	KeyMapping keyJump = KeyMapping(u"key.jump", lwjgl::Keyboard::KEY_SPACE);
	KeyMapping keyFog = KeyMapping(u"key.fog", lwjgl::Keyboard::KEY_F);
	KeyMapping keySneak = KeyMapping(u"key.sneak", lwjgl::Keyboard::KEY_LSHIFT);
	KeyMapping keySprint = KeyMapping(u"key.sprint", lwjgl::Keyboard::KEY_LCONTROL);
	KeyMapping keyDrop = KeyMapping(u"key.drop", lwjgl::Keyboard::KEY_Q);
	KeyMapping keyInventory = KeyMapping(u"key.inventory", lwjgl::Keyboard::KEY_E);
	KeyMapping keyChat = KeyMapping(u"key.chat", lwjgl::Keyboard::KEY_T);

	std::array<KeyMapping*, 11> keyMappings = { &keyUp, &keyLeft, &keyDown, &keyRight, &keyJump, &keySneak, &keySprint, &keyDrop, &keyInventory, &keyChat, &keyFog };

protected:
	Minecraft &minecraft;

private:
	std::unique_ptr<File> optionsFile;

public:
	int_t difficulty = 2;

	bool hideGui = false;
	int_t thirdPersonView = 0;
	bool showDebugInfo = false;
	bool showHitboxes = false;
	bool advancedItemTooltips = false;
	bool showRecipeButton = true;
	bool doubleTapSprint = true;
	bool smoothCamera = false;

	jstring username = u"";
	jstring lastMpIp = u"";

	Options(Minecraft &minecraft);
	void open(File *optionsFile);
	void openFile(const File &file);  // tests: options.txt somewhere else
	void applyLanguage();
	void applyVsync();
	void setUsername(const jstring &username);

	jstring getKeyDescription(int_t i);
	jstring getKeyMessage(int_t i);

	void setKey(int_t i, int_t key);
	void set(Option::Element &option, float value);
	void toggle(Option::Element &option, int_t add);

	float getProgressValue(Option::Element &option);
	bool getBooleanValue(Option::Element &option);

	jstring getMessage(Option::Element &option);
	static jstring getKeyName(int_t key);

	void load();

private:
	float readFloat(const std::string &s);

public:
	void save();
};
