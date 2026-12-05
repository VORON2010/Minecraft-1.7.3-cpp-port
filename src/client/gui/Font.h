#pragma once

#include <array>
#include <string>
#include <vector>

#include "java/Type.h"
#include "java/String.h"
#include "java/Random.h"

class Options;
class Textures;

// 1.5.2 TextRenderer: ascii page from default.png, everything else (and the whole
// text in unicode mode) from /font/glyph_XX.png sized by glyph_sizes.bin
class Font
{
private:
	std::array<int_t, 256> charWidths = {};
	std::array<unsigned char, 65536> glyphSizes = {};
	std::array<int_t, 32> colorCodes = {};
	Textures &textures;
	jstring fontPath;
	int_t boundTexture = -1;

	float x = 0.0f;
	float y = 0.0f;
	bool unicode = false;
	bool bidirectional = false;
	float r = 0.0f, g = 0.0f, b = 0.0f, a = 0.0f;
	int_t color = 0;
	bool obfuscated = false;
	bool bold = false;
	bool italic = false;
	bool underlined = false;
	bool strikethrough = false;

public:
	int_t fontTexture = 0;
	int_t fontHeight = 9;
	Random random;

	Font(Options &options, const jstring &name, Textures &textures, bool unicode = false);
	void initialize(Options &options, const jstring &name, Textures &textures);
	void reload();

private:
	void initGlyphSizes();
	void bindTexture(int_t id);
	float drawGlyph(int_t index, char16_t chr, bool italic);
	float drawBasicGlyph(int_t index, bool italic);
	float drawUnicodeGlyph(char16_t chr, bool italic);
	void resetStyles();
	void drawLayer(const jstring &text, bool shadow);
	int_t drawLayerAligned(const jstring &text, int_t x, int_t y, int_t width, int_t color, bool shadow);
	int_t drawLayer(const jstring &text, int_t x, int_t y, int_t color, bool shadow);
	jstring bidirectionalShaping(const jstring &text);
	int_t indexAtWidth(const jstring &text, int_t width);

public:
	int_t drawShadow(const jstring &str, int_t x, int_t y, int_t color);
	int_t draw(const jstring &str, int_t x, int_t y, int_t color);
	int_t draw(const jstring &str, int_t x, int_t y, int_t color, bool shadow);

	int_t width(const jstring &str);
	int_t width(char16_t chr);
	jstring trim(const jstring &text, int_t width, bool inverse = false);

	std::vector<jstring> split(const jstring &text, int_t width);
	jstring insertLineBreaks(const jstring &text, int_t width);

	// darken draws only the shadow layer (credits draw both layers themselves)
	void splitAndDraw(const jstring &str, int_t x, int_t y, int_t maxWidth, int_t color, bool darken = false);
	int_t splitAndGetHeight(const jstring &str, int_t maxWidth);

	// older names kept for callers
	void drawWordWrap(const jstring &str, int_t x, int_t y, int_t maxWidth, int_t color) { splitAndDraw(str, x, y, maxWidth, color); }
	int_t wordWrapHeight(const jstring &str, int_t maxWidth) { return splitAndGetHeight(str, maxWidth); }

	void setUnicode(bool unicode) { this->unicode = unicode; }
	bool getUnicode() const { return unicode; }
	void setBidirectional(bool bidirectional) { this->bidirectional = bidirectional; }
	bool isBidirectional() const { return bidirectional; }
};
