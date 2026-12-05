#include "client/Options.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>

#include "client/Minecraft.h"
#include "client/User.h"
#include "client/locale/Language.h"

#include "lwjgl/Keyboard.h"

#include "SDL.h"

constexpr Options::Option::Element *Options::Option::values[];

Options::Option::Element Options::Option::MUSIC = { true, false, u"options.music", 0 };
Options::Option::Element Options::Option::SOUND = { true, false, u"options.sound", 1 };
Options::Option::Element Options::Option::INVERT_MOUSE = { false, true, u"options.invertMouse", 2 };
Options::Option::Element Options::Option::SENSITIVITY = { true, false, u"options.sensitivity", 3 };
Options::Option::Element Options::Option::FOV = { true, false, u"options.fov", 4 };
Options::Option::Element Options::Option::GAMMA = { true, false, u"options.gamma", 5 };
// the port keeps render distance as a 4..64 chunk slider
Options::Option::Element Options::Option::RENDER_DISTANCE = { true, false, u"options.renderDistance", 6 };
Options::Option::Element Options::Option::VIEW_BOBBING = { false, true, u"options.viewBobbing", 7 };
Options::Option::Element Options::Option::ANAGLYPH = { false, true, u"options.anaglyph", 8 };
Options::Option::Element Options::Option::ADVANCED_OPENGL = { false, true, u"options.advancedOpengl", 9 };
Options::Option::Element Options::Option::LIMIT_FRAMERATE = { false, false, u"options.framerateLimit", 10 };
Options::Option::Element Options::Option::DIFFICULTY = { false, false, u"options.difficulty", 11 };
Options::Option::Element Options::Option::GRAPHICS = { false, false, u"options.graphics", 12 };
Options::Option::Element Options::Option::AMBIENT_OCCLUSION = { false, false, u"options.ao", 13 };
Options::Option::Element Options::Option::GUI_SCALE = { false, false, u"options.guiScale", 14 };
Options::Option::Element Options::Option::RENDER_CLOUDS = { false, true, u"options.renderClouds", 15 };
Options::Option::Element Options::Option::PARTICLES = { false, false, u"options.particles", 16 };
Options::Option::Element Options::Option::CHAT_VISIBILITY = { false, false, u"options.chat.visibility", 17 };
Options::Option::Element Options::Option::CHAT_COLOR = { false, true, u"options.chat.color", 18 };
Options::Option::Element Options::Option::CHAT_LINKS = { false, true, u"options.chat.links", 19 };
Options::Option::Element Options::Option::CHAT_OPACITY = { true, false, u"options.chat.opacity", 20 };
Options::Option::Element Options::Option::CHAT_LINKS_PROMPT = { false, true, u"options.chat.links.prompt", 21 };
Options::Option::Element Options::Option::USE_SERVER_TEXTURES = { false, true, u"options.serverTextures", 22 };
Options::Option::Element Options::Option::SNOOPER_ENABLED = { false, true, u"options.snooper", 23 };
Options::Option::Element Options::Option::USE_FULLSCREEN = { false, true, u"options.fullscreen", 24 };
Options::Option::Element Options::Option::ENABLE_VSYNC = { false, true, u"options.vsync", 25 };
Options::Option::Element Options::Option::SHOW_CAPE = { false, true, u"options.showCape", 26 };
Options::Option::Element Options::Option::TOUCHSCREEN = { false, true, u"options.touchscreen", 27 };
Options::Option::Element Options::Option::CHAT_SCALE = { true, false, u"options.chat.scale", 28 };
Options::Option::Element Options::Option::CHAT_WIDTH = { true, false, u"options.chat.width", 29 };
Options::Option::Element Options::Option::CHAT_HEIGHT_FOCUSED = { true, false, u"options.chat.height.focused", 30 };
Options::Option::Element Options::Option::CHAT_HEIGHT_UNFOCUSED = { true, false, u"options.chat.height.unfocused", 31 };
Options::Option::Element Options::Option::RAY_TRACING = { false, true, u"options.rayTracing", 32 };

Options::Option::Element *Options::Option::byId(int_t id)
{
	for (Element *e : values)
		if (e->id == id)
			return e;
	return nullptr;
}

const char16_t *Options::RENDER_DISTANCE_NAMES[] = {
	u"options.renderDistance.far",
	u"options.renderDistance.normal",
	u"options.renderDistance.short",
	u"options.renderDistance.tiny",
	u"options.renderDistance.extreme"
};
const char16_t *Options::LIMIT_FRAMERATE_NAMES[] = {
	u"performance.max",
	u"performance.balanced",
	u"performance.powersaver"
};
const char16_t *Options::GUI_SCALE_NAMES[] = {
	u"options.guiScale.auto",
	u"options.guiScale.small",
	u"options.guiScale.normal",
	u"options.guiScale.large"
};
const char16_t *Options::DIFFICULTY_NAMES[] = {
	u"options.difficulty.peaceful",
	u"options.difficulty.easy",
	u"options.difficulty.normal",
	u"options.difficulty.hard"
};
const char16_t *Options::CHAT_VISIBILITY_NAMES[] = {
	u"options.chat.visibility.full",
	u"options.chat.visibility.system",
	u"options.chat.visibility.hidden"
};
const char16_t *Options::PARTICLE_NAMES[] = {
	u"options.particles.all",
	u"options.particles.decreased",
	u"options.particles.minimal"
};
const char16_t *Options::AMBIENT_OCCLUSION_NAMES[] = {
	u"options.ao.off",
	u"options.ao.min",
	u"options.ao.max"
};

Options::Options(Minecraft &minecraft) : minecraft(minecraft)
{

}

void Options::open(File *optionsFile)
{
	this->optionsFile.reset(File::open(*optionsFile, u"options.txt"));
	if (minecraft.user != nullptr)
		setUsername(minecraft.user->name);
	load();
	if (minecraft.user != nullptr)
		minecraft.user->name = username;
	save();
}

void Options::openFile(const File &file)
{
	optionsFile.reset(File::open(file.toString()));
}

void Options::applyLanguage()
{
	Language &l = Language::getInstance();
	l.loadLanguage(language, false);
	if (minecraft.font != nullptr)
	{
		minecraft.font->setUnicode(l.isUnicode());
		minecraft.font->setBidirectional(Language::isRightToLeft(language));
	}
}

void Options::setUsername(const jstring &username)
{
	if (!username.empty())
		this->username = username.substr(0, 16);
}

int_t Options::chatWidthPx(float value)
{
	return static_cast<int_t>(std::floor(value * (320 - 40) + 40));
}

int_t Options::chatHeightPx(float value)
{
	return static_cast<int_t>(std::floor(value * (180 - 20) + 20));
}

jstring Options::getKeyName(int_t key)
{
	if (key < 0)
		return Language::getInstance().translate(u"key.mouseButton", { String::toString(key + 101) });
	return lwjgl::Keyboard::getKeyName(key);
}

jstring Options::getKeyDescription(int_t i)
{
	return Language::getInstance().getElement(keyMappings[i]->name);
}

jstring Options::getKeyMessage(int_t i)
{
	return getKeyName(keyMappings[i]->key);
}

void Options::setKey(int_t i, int_t key)
{
	keyMappings[i]->key = key;
	save();
}

void Options::set(Option::Element &option, float value)
{
	if (&option == &Option::MUSIC)
	{
		music = value;
		minecraft.reloadSound();
	}
	else if (&option == &Option::SOUND)
	{
		sound = value;
		minecraft.reloadSound();
	}
	else if (&option == &Option::SENSITIVITY)
		mouseSensitivity = value;
	else if (&option == &Option::FOV)
		fov = value;
	else if (&option == &Option::GAMMA)
		gamma = value;
	else if (&option == &Option::CHAT_OPACITY)
		chatOpacity = value;
	else if (&option == &Option::CHAT_HEIGHT_FOCUSED)
		focusedChatHeight = value;
	else if (&option == &Option::CHAT_HEIGHT_UNFOCUSED)
		unfocusedChatHeight = value;
	else if (&option == &Option::CHAT_WIDTH)
		chatWidth = value;
	else if (&option == &Option::CHAT_SCALE)
		chatScale = value;
	else if (&option == &Option::RENDER_DISTANCE)
	{
		// logarithmic: short distances get more of the slider
		double v = std::pow(static_cast<double>(MAX_RENDER_CHUNKS) / MIN_RENDER_CHUNKS, static_cast<double>(value));
		renderChunks = static_cast<int_t>(std::lround(MIN_RENDER_CHUNKS * v));
		if (renderChunks < MIN_RENDER_CHUNKS) renderChunks = MIN_RENDER_CHUNKS;
		if (renderChunks > MAX_RENDER_CHUNKS) renderChunks = MAX_RENDER_CHUNKS;
	}
}

void Options::setLegacyViewDistance(int_t v)
{
	// far, normal, short, tiny, extreme
	static const int_t radius[5] = { 16, 8, 4, 4, 32 };
	viewDistance = v;
	renderChunks = v >= 0 && v < 5 ? radius[v] : 16;
}

void Options::toggle(Option::Element &option, int_t add)
{
	if (&option == &Option::INVERT_MOUSE)
		invertYMouse = !invertYMouse;
	else if (&option == &Option::RENDER_DISTANCE)
		setLegacyViewDistance((viewDistance + add + 5) % 5);
	else if (&option == &Option::GUI_SCALE)
		guiScale = (guiScale + add) & 3;
	else if (&option == &Option::PARTICLES)
		particles = (particles + add) % 3;
	else if (&option == &Option::VIEW_BOBBING)
		bobView = !bobView;
	else if (&option == &Option::RENDER_CLOUDS)
		renderClouds = !renderClouds;
	else if (&option == &Option::ADVANCED_OPENGL)
	{
		advancedOpengl = !advancedOpengl;
		minecraft.levelRenderer.allChanged();
	}
	else if (&option == &Option::ANAGLYPH)
	{
		anaglyph3d = !anaglyph3d;
		minecraft.textures.reloadAll();
	}
	else if (&option == &Option::LIMIT_FRAMERATE)
		limitFramerate = (limitFramerate + add + 3) % 3;
	else if (&option == &Option::DIFFICULTY)
		difficulty = (difficulty + add) & 3;
	else if (&option == &Option::GRAPHICS)
	{
		fancyGraphics = !fancyGraphics;
		minecraft.levelRenderer.allChanged();
	}
	else if (&option == &Option::AMBIENT_OCCLUSION)
	{
		ambientOcclusion = (ambientOcclusion + add) % 3;
		minecraft.levelRenderer.allChanged();
	}
	else if (&option == &Option::CHAT_VISIBILITY)
		chatVisibility = (chatVisibility + add) % 3;
	else if (&option == &Option::CHAT_COLOR)
		chatColors = !chatColors;
	else if (&option == &Option::CHAT_LINKS)
		chatLinks = !chatLinks;
	else if (&option == &Option::CHAT_LINKS_PROMPT)
		chatLinksPrompt = !chatLinksPrompt;
	else if (&option == &Option::USE_SERVER_TEXTURES)
		serverTextures = !serverTextures;
	else if (&option == &Option::SNOOPER_ENABLED)
		snooperEnabled = !snooperEnabled;
	else if (&option == &Option::SHOW_CAPE)
		showCape = !showCape;
	else if (&option == &Option::TOUCHSCREEN)
		touchscreen = !touchscreen;
	else if (&option == &Option::USE_FULLSCREEN)
	{
		fullscreen = !fullscreen;
		if (minecraft.isFullscreen() != fullscreen)
			minecraft.toggleFullscreen();
	}
	else if (&option == &Option::ENABLE_VSYNC)
	{
		vsync = !vsync;
		applyVsync();
	}
	else if (&option == &Option::RAY_TRACING)
		rayTracing = !rayTracing;

	save();
}

void Options::applyVsync()
{
	SDL_GL_SetSwapInterval(vsync ? 1 : 0);
}

float Options::getProgressValue(Option::Element &option)
{
	if (&option == &Option::FOV)
		return fov;
	if (&option == &Option::GAMMA)
		return gamma;
	if (&option == &Option::MUSIC)
		return music;
	if (&option == &Option::SOUND)
		return sound;
	if (&option == &Option::SENSITIVITY)
		return mouseSensitivity;
	if (&option == &Option::CHAT_OPACITY)
		return chatOpacity;
	if (&option == &Option::CHAT_HEIGHT_FOCUSED)
		return focusedChatHeight;
	if (&option == &Option::CHAT_HEIGHT_UNFOCUSED)
		return unfocusedChatHeight;
	if (&option == &Option::CHAT_SCALE)
		return chatScale;
	if (&option == &Option::CHAT_WIDTH)
		return chatWidth;
	if (&option == &Option::RENDER_DISTANCE)
		return static_cast<float>(std::log(static_cast<double>(renderChunks) / MIN_RENDER_CHUNKS) /
		                          std::log(static_cast<double>(MAX_RENDER_CHUNKS) / MIN_RENDER_CHUNKS));
	return 0.0f;
}

bool Options::getBooleanValue(Option::Element &option)
{
	if (&option == &Option::INVERT_MOUSE) return invertYMouse;
	if (&option == &Option::VIEW_BOBBING) return bobView;
	if (&option == &Option::ANAGLYPH) return anaglyph3d;
	if (&option == &Option::ADVANCED_OPENGL) return advancedOpengl;
	if (&option == &Option::RENDER_CLOUDS) return renderClouds;
	if (&option == &Option::CHAT_COLOR) return chatColors;
	if (&option == &Option::CHAT_LINKS) return chatLinks;
	if (&option == &Option::CHAT_LINKS_PROMPT) return chatLinksPrompt;
	if (&option == &Option::USE_SERVER_TEXTURES) return serverTextures;
	if (&option == &Option::SNOOPER_ENABLED) return snooperEnabled;
	if (&option == &Option::USE_FULLSCREEN) return fullscreen;
	if (&option == &Option::ENABLE_VSYNC) return vsync;
	if (&option == &Option::SHOW_CAPE) return showCape;
	if (&option == &Option::TOUCHSCREEN) return touchscreen;
	if (&option == &Option::RAY_TRACING) return rayTracing;
	return false;
}

namespace
{
	jstring translateIndexed(const char16_t *const *keys, int_t count, int_t value)
	{
		if (value < 0 || value >= count)
			value = 0;
		return Language::getInstance().getElement(keys[value]);
	}

	jstring num(int_t v)
	{
		return String::toString(v);
	}
}

jstring Options::getMessage(Option::Element &option)
{
	Language &l = Language::getInstance();
	jstring result = l.getElement(option.captionId) + u": ";

	if (option.isProgress)
	{
		float v = getProgressValue(option);
		if (&option == &Option::RENDER_DISTANCE)
			return result + num(renderChunks);
		if (&option == &Option::SENSITIVITY)
		{
			if (v == 0.0f)
				return result + l.getElement(u"options.sensitivity.min");
			return v == 1.0f ? result + l.getElement(u"options.sensitivity.max") : result + num(static_cast<int_t>(v * 200.0f)) + u"%";
		}
		if (&option == &Option::FOV)
		{
			if (v == 0.0f)
				return result + l.getElement(u"options.fov.min");
			return v == 1.0f ? result + l.getElement(u"options.fov.max") : result + num(static_cast<int_t>(70.0f + v * 40.0f));
		}
		if (&option == &Option::GAMMA)
		{
			if (v == 0.0f)
				return result + l.getElement(u"options.gamma.min");
			return v == 1.0f ? result + l.getElement(u"options.gamma.max") : result + u"+" + num(static_cast<int_t>(v * 100.0f)) + u"%";
		}
		if (&option == &Option::CHAT_OPACITY)
			return result + num(static_cast<int_t>(v * 90.0f + 10.0f)) + u"%";
		if (&option == &Option::CHAT_HEIGHT_UNFOCUSED || &option == &Option::CHAT_HEIGHT_FOCUSED)
			return result + num(chatHeightPx(v)) + u"px";
		if (&option == &Option::CHAT_WIDTH)
			return result + num(chatWidthPx(v)) + u"px";
		return v == 0.0f ? result + l.getElement(u"options.off") : result + num(static_cast<int_t>(v * 100.0f)) + u"%";
	}
	if (option.isBoolean)
		return result + l.getElement(getBooleanValue(option) ? u"options.on" : u"options.off");
	if (&option == &Option::DIFFICULTY)
		return result + translateIndexed(DIFFICULTY_NAMES, 4, difficulty);
	if (&option == &Option::GUI_SCALE)
		return result + translateIndexed(GUI_SCALE_NAMES, 4, guiScale);
	if (&option == &Option::CHAT_VISIBILITY)
		return result + translateIndexed(CHAT_VISIBILITY_NAMES, 3, chatVisibility);
	if (&option == &Option::PARTICLES)
		return result + translateIndexed(PARTICLE_NAMES, 3, particles);
	if (&option == &Option::LIMIT_FRAMERATE)
		return result + translateIndexed(LIMIT_FRAMERATE_NAMES, 3, limitFramerate);
	if (&option == &Option::AMBIENT_OCCLUSION)
		return result + translateIndexed(AMBIENT_OCCLUSION_NAMES, 3, ambientOcclusion);
	if (&option == &Option::GRAPHICS)
		return result + l.getElement(fancyGraphics ? u"options.graphics.fancy" : u"options.graphics.fast");
	return result;
}

namespace
{
	int_t parseInt(const std::string &s)
	{
		return std::stoi(s);
	}

	// Float.toString: the shortest form that reads back the same
	std::string javaFloat(float v)
	{
		if (v == std::floor(v) && std::fabs(v) < 1.0e7f)
		{
			char buf[32];
			std::snprintf(buf, sizeof(buf), "%.1f", static_cast<double>(v));
			return buf;
		}
		char buf[32];
		for (int p = 1; p <= 9; p++)
		{
			std::snprintf(buf, sizeof(buf), "%.*g", p, static_cast<double>(v));
			if (std::strtof(buf, nullptr) == v)
				break;
		}
		return buf;
	}
}

void Options::load()
{
	bool haveRenderChunks = false;
	if (!optionsFile->exists())
		return;

	std::unique_ptr<std::istream> is(optionsFile->toStreamIn());
	if (!is)
		return;

	std::string line;
	while (std::getline(*is, line))
	{
		if (!line.empty() && line.back() == '\r')
			line.pop_back();

		size_t pos = line.find(':');
		if (pos == std::string::npos)
			continue;

		std::string key = line.substr(0, pos);
		std::string value = line.substr(pos + 1);
		// 1.5.2 splits on ':' and takes the second piece
		std::string first = value.substr(0, value.find(':'));

		try
		{
			if (key == "music") music = readFloat(first);
			if (key == "sound") sound = readFloat(first);
			if (key == "mouseSensitivity") mouseSensitivity = readFloat(first);
			if (key == "fov") fov = readFloat(first);
			if (key == "gamma") gamma = readFloat(first);
			if (key == "invertYMouse") invertYMouse = first == "true";
			if (key == "viewDistance")
			{
				int_t v = parseInt(first);
				if (v < 0 || v > 4)
					v = 0;
				if (!haveRenderChunks)
					setLegacyViewDistance(v);
			}
			if (key == "renderChunks")
			{
				renderChunks = parseInt(first);
				if (renderChunks < MIN_RENDER_CHUNKS) renderChunks = MIN_RENDER_CHUNKS;
				if (renderChunks > MAX_RENDER_CHUNKS) renderChunks = MAX_RENDER_CHUNKS;
				haveRenderChunks = true;
			}
			if (key == "guiScale")
			{
				guiScale = parseInt(first);
				if (guiScale < 0) guiScale = 0;
				if (guiScale > 3) guiScale = 3;
			}
			if (key == "particles") particles = parseInt(first);
			if (key == "bobView") bobView = first == "true";
			if (key == "anaglyph3d") anaglyph3d = first == "true";
			if (key == "advancedOpengl") advancedOpengl = first == "true";
			// fpsLimit in 1.5.2, limitFramerate in older ports
			if (key == "fpsLimit" || key == "limitFramerate")
			{
				limitFramerate = static_cast<int_t>(readFloat(first));
				if (limitFramerate < 0) limitFramerate = 0;
				if (limitFramerate > 2) limitFramerate = 2;
			}
			if (key == "difficulty") difficulty = parseInt(first);
			if (key == "fancyGraphics") fancyGraphics = first == "true";
			if (key == "ao")
			{
				if (first == "true")
					ambientOcclusion = 2;
				else if (first == "false")
					ambientOcclusion = 0;
				else
					ambientOcclusion = parseInt(first);
			}
			if (key == "clouds") renderClouds = first == "true";
			if (key == "skin") skin = String::fromUTF8(first);
			if (key == "lastServer") lastMpIp = String::fromUTF8(first);
			if (key == "lang" && !first.empty()) language = String::fromUTF8(first);
			if (key == "chatVisibility") chatVisibility = parseInt(first);
			if (key == "chatColors") chatColors = first == "true";
			if (key == "chatLinks") chatLinks = first == "true";
			if (key == "chatLinksPrompt") chatLinksPrompt = first == "true";
			if (key == "chatOpacity") chatOpacity = readFloat(first);
			if (key == "serverTextures") serverTextures = first == "true";
			if (key == "snooperEnabled") snooperEnabled = first == "true";
			if (key == "fullscreen") fullscreen = first == "true";
			if (key == "enableVsync") vsync = first == "true";
			if (key == "hideServerAddress") hideServerAddress = first == "true";
			if (key == "advancedItemTooltips") advancedItemTooltips = first == "true";
			if (key == "pauseOnLostFocus") pauseOnUnfocus = first == "true";
			if (key == "showCape") showCape = first == "true";
			if (key == "touchscreen") touchscreen = first == "true";
			if (key == "overrideHeight") overrideHeight = parseInt(first);
			if (key == "overrideWidth") overrideWidth = parseInt(first);
			if (key == "heldItemTooltips") itemInHandTooltips = first == "true";
			if (key == "chatHeightFocused") focusedChatHeight = readFloat(first);
			if (key == "chatHeightUnfocused") unfocusedChatHeight = readFloat(first);
			if (key == "chatScale") chatScale = readFloat(first);
			if (key == "chatWidth") chatWidth = readFloat(first);
			// port options
			if (key == "doubleTapSprint") doubleTapSprint = first == "true";
			if (key == "rayTracing") rayTracing = first == "true";
			if (key == "username") setUsername(String::fromUTF8(first));

			jstring jkey = String::fromUTF8(key);
			for (size_t i = 0; i < keyMappings.size(); i++)
			{
				if (jkey == u"key_" + keyMappings[i]->name)
					keyMappings[i]->key = parseInt(first);
			}
		}
		catch (const std::exception &)
		{
			std::cerr << "Skipping bad option: " << line << '\n';
		}
	}
}

float Options::readFloat(const std::string &s)
{
	if (s == "true")
		return 1.0f;
	else if (s == "false")
		return 0.0f;
	else
		return std::stof(s);
}

void Options::save()
{
	if (optionsFile == nullptr)
		return;
	std::unique_ptr<std::ostream> os(optionsFile->toStreamOut());
	if (!os)
		return;

	*os << std::boolalpha;
	*os << "music:" << javaFloat(music) << '\n';
	*os << "sound:" << javaFloat(sound) << '\n';
	*os << "invertYMouse:" << invertYMouse << '\n';
	*os << "mouseSensitivity:" << javaFloat(mouseSensitivity) << '\n';
	*os << "fov:" << javaFloat(fov) << '\n';
	*os << "gamma:" << javaFloat(gamma) << '\n';
	*os << "viewDistance:" << viewDistance << '\n';
	*os << "guiScale:" << guiScale << '\n';
	*os << "particles:" << particles << '\n';
	*os << "bobView:" << bobView << '\n';
	*os << "anaglyph3d:" << anaglyph3d << '\n';
	*os << "advancedOpengl:" << advancedOpengl << '\n';
	*os << "fpsLimit:" << limitFramerate << '\n';
	*os << "difficulty:" << difficulty << '\n';
	*os << "fancyGraphics:" << fancyGraphics << '\n';
	*os << "ao:" << ambientOcclusion << '\n';
	*os << "clouds:" << renderClouds << '\n';
	*os << "skin:" << String::toUTF8(skin) << '\n';
	*os << "lastServer:" << String::toUTF8(lastMpIp) << '\n';
	*os << "lang:" << String::toUTF8(language) << '\n';
	*os << "chatVisibility:" << chatVisibility << '\n';
	*os << "chatColors:" << chatColors << '\n';
	*os << "chatLinks:" << chatLinks << '\n';
	*os << "chatLinksPrompt:" << chatLinksPrompt << '\n';
	*os << "chatOpacity:" << javaFloat(chatOpacity) << '\n';
	*os << "serverTextures:" << serverTextures << '\n';
	*os << "snooperEnabled:" << snooperEnabled << '\n';
	*os << "fullscreen:" << fullscreen << '\n';
	*os << "enableVsync:" << vsync << '\n';
	*os << "hideServerAddress:" << hideServerAddress << '\n';
	*os << "advancedItemTooltips:" << advancedItemTooltips << '\n';
	*os << "pauseOnLostFocus:" << pauseOnUnfocus << '\n';
	*os << "showCape:" << showCape << '\n';
	*os << "touchscreen:" << touchscreen << '\n';
	*os << "overrideWidth:" << overrideWidth << '\n';
	*os << "overrideHeight:" << overrideHeight << '\n';
	*os << "heldItemTooltips:" << itemInHandTooltips << '\n';
	*os << "chatHeightFocused:" << javaFloat(focusedChatHeight) << '\n';
	*os << "chatHeightUnfocused:" << javaFloat(unfocusedChatHeight) << '\n';
	*os << "chatScale:" << javaFloat(chatScale) << '\n';
	*os << "chatWidth:" << javaFloat(chatWidth) << '\n';

	for (size_t i = 0; i < keyMappings.size(); i++)
		*os << "key_" << String::toUTF8(keyMappings[i]->name) << ':' << keyMappings[i]->key << '\n';

	// port options
	*os << "renderChunks:" << renderChunks << '\n';
	*os << "doubleTapSprint:" << doubleTapSprint << '\n';
	*os << "rayTracing:" << rayTracing << '\n';
	*os << "username:" << String::toUTF8(username) << '\n';
}
