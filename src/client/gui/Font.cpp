#include "pc/OpenGL.h"
#include "client/gui/Font.h"

#include <algorithm>
#include <cstdio>
#include <memory>

#include "SharedConstants.h"
#include "client/Options.h"
#include "client/renderer/Textures.h"
#include "client/renderer/Tesselator.h"

#include "java/BufferedImage.h"
#include "java/Resource.h"

Font::Font(Options &options, const jstring &name, Textures &textures, bool unicode) : textures(textures), fontPath(name), unicode(unicode)
{
	initialize(options, name, textures);
}

void Font::initialize(Options &options, const jstring &name, Textures &textures)
{
	fontPath = name;
	reload();

	for (int_t i = 0; i < 32; i++)
	{
		int_t br = (i >> 3 & 1) * 85;
		int_t cr = (i >> 2 & 1) * 170 + br;
		int_t cg = (i >> 1 & 1) * 170 + br;
		int_t cb = (i >> 0 & 1) * 170 + br;
		if (i == 6)
			cr += 85;

		if (options.anaglyph3d)
		{
			int_t ar = (cr * 30 + cg * 59 + cb * 11) / 100;
			int_t ag = (cr * 30 + cg * 70) / 100;
			int_t ab = (cr * 30 + cb * 70) / 100;
			cr = ar;
			cg = ag;
			cb = ab;
		}

		if (i >= 16)
		{
			cr /= 4;
			cg /= 4;
			cb /= 4;
		}

		colorCodes[i] = (cr & 0xFF) << 16 | (cg & 0xFF) << 8 | (cb & 0xFF);
	}
}

void Font::reload()
{
	initGlyphSizes();

	BufferedImage img = textures.getResourceImage(fontPath);
	int_t w = img.getWidth();
	const unsigned char *rawPixels = img.getRawPixels();
	int_t cellSize = w / 16;

	for (int_t i = 0; i < 256; i++)
	{
		int_t xt = i % 16;
		int_t yt = i / 16;

		int_t px = cellSize - 1;
		for (; px >= 0; px--)
		{
			int_t xPixel = xt * cellSize + px;
			bool emptyColumn = true;
			for (int_t py = 0; py < cellSize && emptyColumn; py++)
			{
				int_t yPixel = (yt * cellSize + py) * w;
				if ((rawPixels[(xPixel + yPixel) * 4 + 3] & 0xFF) > 0)
					emptyColumn = false;
			}
			if (!emptyColumn)
				break;
		}

		if (i == 32)
			px = w / 64;
		// same as 1.5.2 (x + 2) for a 128 px sheet, scaled for bigger packs
		charWidths[i] = (128 * px + 256) / w;
	}

	fontTexture = textures.loadTexture(fontPath);
}

void Font::initGlyphSizes()
{
	glyphSizes.fill(0);
	try
	{
		std::unique_ptr<std::istream> is(Resource::getResource(u"/font/glyph_sizes.bin"));
		if (is)
			is->read(reinterpret_cast<char *>(glyphSizes.data()), glyphSizes.size());
	}
	catch (const std::exception &)
	{
	}
}

void Font::bindTexture(int_t id)
{
	if (id != boundTexture)
	{
		glBindTexture(GL_TEXTURE_2D, id);
		boundTexture = id;
	}
}

float Font::drawGlyph(int_t index, char16_t chr, bool italic)
{
	if (chr == u' ')
		return 4.0f;
	return index > 0 && !unicode ? drawBasicGlyph(index + 32, italic) : drawUnicodeGlyph(chr, italic);
}

float Font::drawBasicGlyph(int_t index, bool italic)
{
	float u = static_cast<float>(index % 16 * 8);
	float v = static_cast<float>(index / 16 * 8);
	float slant = italic ? 1.0f : 0.0f;
	bindTexture(fontTexture);
	float cw = static_cast<float>(charWidths[index]) - 0.01f;
	glBegin(GL_TRIANGLE_STRIP);
	glTexCoord2f(u / 128.0f, v / 128.0f);
	glVertex3f(x + slant, y, 0.0f);
	glTexCoord2f(u / 128.0f, (v + 7.99f) / 128.0f);
	glVertex3f(x - slant, y + 7.99f, 0.0f);
	glTexCoord2f((u + cw) / 128.0f, v / 128.0f);
	glVertex3f(x + cw + slant, y, 0.0f);
	glTexCoord2f((u + cw) / 128.0f, (v + 7.99f) / 128.0f);
	glVertex3f(x + cw - slant, y + 7.99f, 0.0f);
	glEnd();
	return static_cast<float>(charWidths[index]);
}

float Font::drawUnicodeGlyph(char16_t chr, bool italic)
{
	unsigned char size = glyphSizes[chr];
	if (size == 0)
		return 0.0f;

	char name[32];
	std::snprintf(name, sizeof(name), "/font/glyph_%02X.png", static_cast<unsigned>(chr / 256));
	bindTexture(textures.loadTexture(String::fromUTF8(name)));

	int_t start = size >> 4;
	int_t end = size & 15;
	float left = static_cast<float>(start);
	float right = static_cast<float>(end + 1);
	float u = static_cast<float>(chr % 16 * 16) + left;
	float v = static_cast<float>((chr & 255) / 16 * 16);
	float gw = right - left - 0.02f;
	float slant = italic ? 1.0f : 0.0f;
	glBegin(GL_TRIANGLE_STRIP);
	glTexCoord2f(u / 256.0f, v / 256.0f);
	glVertex3f(x + slant, y, 0.0f);
	glTexCoord2f(u / 256.0f, (v + 15.98f) / 256.0f);
	glVertex3f(x - slant, y + 7.99f, 0.0f);
	glTexCoord2f((u + gw) / 256.0f, v / 256.0f);
	glVertex3f(x + gw / 2.0f + slant, y, 0.0f);
	glTexCoord2f((u + gw) / 256.0f, (v + 15.98f) / 256.0f);
	glVertex3f(x + gw / 2.0f - slant, y + 7.99f, 0.0f);
	glEnd();
	return (right - left) / 2.0f + 1.0f;
}

int_t Font::drawShadow(const jstring &str, int_t x, int_t y, int_t color)
{
	return draw(str, x, y, color, true);
}

int_t Font::draw(const jstring &str, int_t x, int_t y, int_t color)
{
	return draw(str, x, y, color, false);
}

int_t Font::draw(const jstring &str, int_t x, int_t y, int_t color, bool shadow)
{
	resetStyles();
	jstring text = bidirectional ? bidirectionalShaping(str) : str;

	int_t result;
	if (shadow)
	{
		result = drawLayer(text, x + 1, y + 1, color, true);
		result = std::max(result, drawLayer(text, x, y, color, false));
	}
	else
		result = drawLayer(text, x, y, color, false);
	return result;
}

namespace
{
	int_t bidiClass(char16_t c)
	{
		// 1 = right-to-left letter, 2 = left-to-right letter, 0 = neutral
		if ((c >= 0x0590 && c <= 0x08FF) || (c >= 0xFB1D && c <= 0xFDFF) || (c >= 0xFE70 && c <= 0xFEFF))
			return 1;
		if ((c >= u'A' && c <= u'Z') || (c >= u'a' && c <= u'z') || (c >= u'0' && c <= u'9') || (c >= 0xC0 && c < 0x0590))
			return 2;
		return 0;
	}
}

// java.text.Bidi with DIRECTION_DEFAULT_LEFT_TO_RIGHT, reduced to runs of strong letters
jstring Font::bidirectionalShaping(const jstring &text)
{
	bool needs = false;
	for (char16_t c : text)
		if (bidiClass(c) == 1)
			needs = true;
	if (!needs)
		return text;

	int_t base = 2;
	for (char16_t c : text)
	{
		int_t k = bidiClass(c);
		if (k != 0)
		{
			base = k;
			break;
		}
	}

	// split into runs; neutrals take the direction of the run before them, or the base one
	std::vector<std::pair<int_t, jstring>> runs;
	for (char16_t c : text)
	{
		int_t k = bidiClass(c);
		if (k == 0)
			k = runs.empty() ? base : runs.back().first;
		if (runs.empty() || runs.back().first != k)
			runs.push_back({ k, jstring() });
		runs.back().second += c;
	}

	auto reverseRun = [](const jstring &s)
	{
		jstring out;
		for (size_t i = s.size(); i-- > 0;)
		{
			char16_t c = s[i];
			if (c == u'(')
				c = u')';
			else if (c == u')')
				c = u'(';
			out += c;
		}
		return out;
	};

	jstring out;
	if (base == 1)
	{
		for (size_t i = runs.size(); i-- > 0;)
			out += runs[i].first == 1 ? reverseRun(runs[i].second) : runs[i].second;
	}
	else
	{
		for (auto &run : runs)
			out += run.first == 1 ? reverseRun(run.second) : run.second;
	}
	return out;
}

void Font::resetStyles()
{
	obfuscated = false;
	bold = false;
	italic = false;
	underlined = false;
	strikethrough = false;
}

void Font::drawLayer(const jstring &text, bool shadow)
{
	static const jstring codes = u"0123456789abcdefklmnor";
	const jstring &valid = SharedConstants::acceptableLetters;

	for (size_t i = 0; i < text.length(); i++)
	{
		char16_t c = text[i];
		if (c == 167 && i + 1 < text.length())
		{
			char16_t code = text[i + 1];
			if (code >= u'A' && code <= u'Z')
				code = static_cast<char16_t>(code - u'A' + u'a');
			size_t found = codes.find(code);
			int_t cc = found == jstring::npos ? -1 : static_cast<int_t>(found);
			if (cc < 16)
			{
				obfuscated = false;
				bold = false;
				strikethrough = false;
				underlined = false;
				italic = false;
				if (cc < 0 || cc > 15)
					cc = 15;
				if (shadow)
					cc += 16;
				int_t packed = colorCodes[cc];
				color = packed;
				glColor4f((packed >> 16) / 255.0f, (packed >> 8 & 0xFF) / 255.0f, (packed & 0xFF) / 255.0f, a);
			}
			else if (cc == 16)
				obfuscated = true;
			else if (cc == 17)
				bold = true;
			else if (cc == 18)
				strikethrough = true;
			else if (cc == 19)
				underlined = true;
			else if (cc == 20)
				italic = true;
			else if (cc == 21)
			{
				obfuscated = false;
				bold = false;
				strikethrough = false;
				underlined = false;
				italic = false;
				glColor4f(r, g, b, a);
			}
			i++;
			continue;
		}

		size_t found = valid.find(c);
		int_t index = found == jstring::npos ? -1 : static_cast<int_t>(found);
		if (obfuscated && index > 0)
		{
			int_t other;
			do
				other = random.nextInt(static_cast<int_t>(valid.length()));
			while (charWidths[index + 32] != charWidths[other + 32]);
			index = other;
			c = valid[index];
		}

		float step = unicode ? 0.5f : 1.0f;
		bool shift = (index <= 0 || unicode) && shadow;
		if (shift)
		{
			x -= step;
			y -= step;
		}

		float advance = drawGlyph(index, c, italic);
		if (shift)
		{
			x += step;
			y += step;
		}

		if (bold)
		{
			x += step;
			if (shift)
			{
				x -= step;
				y -= step;
			}
			drawGlyph(index, c, italic);
			x -= step;
			if (shift)
			{
				x += step;
				y += step;
			}
			advance++;
		}

		if (strikethrough || underlined)
		{
			Tesselator &t = Tesselator::instance;
			glDisable(GL_TEXTURE_2D);
			if (strikethrough)
			{
				t.begin();
				t.vertex(x, y + fontHeight / 2, 0.0);
				t.vertex(x + advance, y + fontHeight / 2, 0.0);
				t.vertex(x + advance, y + fontHeight / 2 - 1.0f, 0.0);
				t.vertex(x, y + fontHeight / 2 - 1.0f, 0.0);
				t.end();
			}
			if (underlined)
			{
				t.begin();
				t.vertex(x - 1.0f, y + fontHeight, 0.0);
				t.vertex(x + advance, y + fontHeight, 0.0);
				t.vertex(x + advance, y + fontHeight - 1.0f, 0.0);
				t.vertex(x - 1.0f, y + fontHeight - 1.0f, 0.0);
				t.end();
			}
			glEnable(GL_TEXTURE_2D);
		}

		x += static_cast<float>(static_cast<int_t>(advance));
	}
}

int_t Font::drawLayerAligned(const jstring &text, int_t x, int_t y, int_t width, int_t color, bool shadow)
{
	if (bidirectional)
	{
		jstring shaped = bidirectionalShaping(text);
		x = x + width - this->width(shaped);
		return drawLayer(shaped, x, y, color, shadow);
	}
	return drawLayer(text, x, y, color, shadow);
}

int_t Font::drawLayer(const jstring &text, int_t x, int_t y, int_t color, bool shadow)
{
	if ((color & 0xFC000000) == 0)
		color |= 0xFF000000;
	if (shadow)
		color = (color & 0xFCFCFC) >> 2 | (color & 0xFF000000);

	r = (color >> 16 & 0xFF) / 255.0f;
	g = (color >> 8 & 0xFF) / 255.0f;
	b = (color & 0xFF) / 255.0f;
	a = (color >> 24 & 0xFF) / 255.0f;
	glColor4f(r, g, b, a);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	boundTexture = -1;
	this->x = static_cast<float>(x);
	this->y = static_cast<float>(y);
	drawLayer(text, shadow);
	return static_cast<int_t>(this->x);
}

int_t Font::width(const jstring &text)
{
	int_t total = 0;
	bool isBold = false;
	for (size_t i = 0; i < text.length(); i++)
	{
		char16_t c = text[i];
		int_t w = width(c);
		if (w < 0 && i < text.length() - 1)
		{
			c = text[++i];
			if (c == u'l' || c == u'L')
				isBold = true;
			else if (c == u'r' || c == u'R')
				isBold = false;
			w = 0;
		}
		total += w;
		if (isBold)
			total++;
	}
	return total;
}

int_t Font::width(char16_t chr)
{
	if (chr == 167)
		return -1;
	if (chr == u' ')
		return 4;

	size_t found = SharedConstants::acceptableLetters.find(chr);
	if (found != jstring::npos && !unicode)
		return charWidths[found + 32];
	if (glyphSizes[chr] != 0)
	{
		int_t start = glyphSizes[chr] >> 4;
		int_t end = glyphSizes[chr] & 15;
		if (end > 7)
		{
			end = 15;
			start = 0;
		}
		end++;
		return (end - start) / 2 + 1;
	}
	return 0;
}

jstring Font::trim(const jstring &text, int_t maxWidth, bool inverse)
{
	jstring out;
	int_t total = 0;
	int_t start = inverse ? static_cast<int_t>(text.length()) - 1 : 0;
	int_t step = inverse ? -1 : 1;
	bool formatting = false;
	bool isBold = false;

	for (int_t i = start; i >= 0 && i < static_cast<int_t>(text.length()) && total < maxWidth; i += step)
	{
		char16_t c = text[i];
		int_t w = width(c);
		if (formatting)
		{
			formatting = false;
			if (c == u'l' || c == u'L')
				isBold = true;
			else if (c == u'r' || c == u'R')
				isBold = false;
		}
		else if (w < 0)
			formatting = true;
		else
		{
			total += w;
			if (isBold)
				total++;
		}

		if (total > maxWidth)
			break;

		if (inverse)
			out.insert(out.begin(), c);
		else
			out += c;
	}
	return out;
}

namespace
{
	bool isColor(char16_t c)
	{
		return (c >= u'0' && c <= u'9') || (c >= u'a' && c <= u'f') || (c >= u'A' && c <= u'F');
	}

	bool isFormatting(char16_t c)
	{
		return (c >= u'k' && c <= u'o') || (c >= u'K' && c <= u'O') || c == u'r' || c == u'R';
	}

	jstring isolateFormatting(const jstring &text)
	{
		jstring result;
		size_t pos = 0;
		while ((pos = text.find(static_cast<char16_t>(167), pos)) != jstring::npos)
		{
			if (pos < text.length() - 1)
			{
				char16_t c = text[pos + 1];
				if (isColor(c))
					result = jstring(1, static_cast<char16_t>(167)) + c;
				else if (isFormatting(c))
					result += jstring(1, static_cast<char16_t>(167)) + c;
			}
			pos++;
		}
		return result;
	}
}

int_t Font::indexAtWidth(const jstring &text, int_t maxWidth)
{
	int_t len = static_cast<int_t>(text.length());
	int_t total = 0;
	int_t i = 0;
	int_t lastSpace = -1;

	for (bool isBold = false; i < len; i++)
	{
		char16_t c = text[i];
		switch (c)
		{
		case u'\n':
			i--;
			break;
		case 167:
			if (i < len - 1)
			{
				char16_t code = text[++i];
				if (code == u'l' || code == u'L')
					isBold = true;
				else if (code == u'r' || code == u'R' || isColor(code))
					isBold = false;
			}
			break;
		case u' ':
			lastSpace = i;
			// fall through
		default:
			total += width(c);
			if (isBold)
				total++;
			break;
		}

		if (c == u'\n')
		{
			lastSpace = ++i;
			break;
		}

		if (total > maxWidth)
			break;
	}

	return i != len && lastSpace != -1 && lastSpace < i ? lastSpace : i;
}

jstring Font::insertLineBreaks(const jstring &text, int_t maxWidth)
{
	jstring result;
	jstring rest = text;
	while (true)
	{
		int_t index = indexAtWidth(rest, maxWidth);
		if (static_cast<int_t>(rest.length()) <= index)
			return result + rest;
		jstring head = rest.substr(0, index);
		char16_t c = rest[index];
		bool skip = c == u' ' || c == u'\n';
		rest = isolateFormatting(head) + rest.substr(index + (skip ? 1 : 0));
		result += head + u"\n";
	}
}

std::vector<jstring> Font::split(const jstring &text, int_t maxWidth)
{
	// Java String.split: trailing empty pieces are dropped
	std::vector<jstring> lines;
	jstring all = insertLineBreaks(text, maxWidth);
	size_t start = 0;
	while (true)
	{
		size_t end = all.find(u'\n', start);
		lines.push_back(all.substr(start, end == jstring::npos ? jstring::npos : end - start));
		if (end == jstring::npos)
			break;
		start = end + 1;
	}
	while (lines.size() > 1 && lines.back().empty())
		lines.pop_back();
	return lines;
}

void Font::splitAndDraw(const jstring &str, int_t x, int_t y, int_t maxWidth, int_t color, bool darken)
{
	resetStyles();
	this->color = color;
	jstring text = str;
	while (!text.empty() && text.back() == u'\n')
		text.pop_back();
	for (const jstring &line : split(text, maxWidth))
	{
		drawLayerAligned(line, x, y, maxWidth, this->color, darken);
		y += fontHeight;
	}
}

int_t Font::splitAndGetHeight(const jstring &str, int_t maxWidth)
{
	return fontHeight * static_cast<int_t>(split(str, maxWidth).size());
}
