#pragma once

#include <map>
#include <unordered_map>
#include <vector>

#include "java/String.h"

// 1.5.2 Language: list from languages.txt, en_US underneath the chosen one
class Language
{
private:
	static Language singleton;
	std::unordered_map<jstring, jstring> elements;
	std::map<jstring, jstring> languageNames;
	jstring currentCode;
	bool unicode = false;

	Language();

	void loadLanguageNames();
	static bool loadTranslations(std::unordered_map<jstring, jstring> &translations, const jstring &name);

public:
	static Language &getInstance();

	const std::map<jstring, jstring> &getLanguageNames() const { return languageNames; }
	void loadLanguage(const jstring &code, bool forceUpdate);
	const jstring &getCurrentCode() const { return currentCode; }
	bool isUnicode() const { return unicode; }
	static bool isRightToLeft(const jstring &code);

	bool hasTranslation(const jstring &key) const;
	jstring translate(const jstring &key) const { return getElement(key); }
	jstring translate(const jstring &key, const std::vector<jstring> &args) const;
	jstring translateName(const jstring &key) const;

	// String.format for lang strings: %s, %d, %n$s, %%
	static jstring format(const jstring &pattern, const std::vector<jstring> &args);

	jstring getElement(const jstring &elementId) const;
	jstring getElementName(const jstring &elementId) const;
	jstring getElementDesc(const jstring &elementId) const;
};

namespace I18n
{
inline jstring translate(const jstring &key) { return Language::getInstance().translate(key); }
inline jstring translate(const jstring &key, const std::vector<jstring> &args) { return Language::getInstance().translate(key, args); }
}
