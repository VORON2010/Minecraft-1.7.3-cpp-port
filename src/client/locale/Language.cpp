#include "client/locale/Language.h"

#include <memory>

#include "java/Resource.h"

Language Language::singleton;

Language::Language()
{
	loadLanguageNames();
	loadLanguage(u"en_US", false);
}

void Language::loadLanguageNames()
{
	languageNames.clear();
	try
	{
		std::unique_ptr<std::istream> is(Resource::getResource(u"/lang/languages.txt"));
		std::string line;
		while (std::getline(*is, line))
		{
			while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
				line.pop_back();
			size_t pos = line.find('=');
			if (pos == std::string::npos || line.find('=', pos + 1) != std::string::npos)
				continue;
			languageNames[String::fromUTF8(line.substr(0, pos))] = String::fromUTF8(line.substr(pos + 1));
		}
	}
	catch (const std::exception &)
	{
	}
	languageNames[u"en_US"] = u"English (US)";
}

bool Language::loadTranslations(std::unordered_map<jstring, jstring> &translations, const jstring &name)
{
	std::unique_ptr<std::istream> is;
	try
	{
		is.reset(Resource::getResource(u"/lang/" + name + u".lang"));
	}
	catch (const std::exception &)
	{
		return false;
	}
	if (!is)
		return false;

	std::string line;
	while (std::getline(*is, line))
	{
		size_t b = line.find_first_not_of(" \t\r");
		if (b == std::string::npos)
			continue;
		size_t e = line.find_last_not_of(" \t\r");
		line = line.substr(b, e - b + 1);
		if (line[0] == '#')
			continue;
		size_t pos = line.find('=');
		if (pos == std::string::npos)
			continue;
		translations[String::fromUTF8(line.substr(0, pos))] = String::fromUTF8(line.substr(pos + 1));
	}
	return true;
}

void Language::loadLanguage(const jstring &code, bool forceUpdate)
{
	if (!forceUpdate && code == currentCode)
		return;

	std::unordered_map<jstring, jstring> translations;
	loadTranslations(translations, u"en_US");
	loadTranslations(translations, u"stats_US");

	unicode = false;
	if (code != u"en_US")
	{
		std::unordered_map<jstring, jstring> local;
		if (!loadTranslations(local, code))
			return;
		for (auto &entry : local)
		{
			if (!unicode)
			{
				for (char16_t c : entry.second)
				{
					if (c >= 256)
					{
						unicode = true;
						break;
					}
				}
			}
			translations[entry.first] = entry.second;
		}
	}

	currentCode = code;
	elements.swap(translations);
}

bool Language::isRightToLeft(const jstring &code)
{
	return code == u"ar_SA" || code == u"he_IL";
}

Language &Language::getInstance()
{
	return singleton;
}

bool Language::hasTranslation(const jstring &key) const
{
	return elements.find(key) != elements.end();
}

jstring Language::format(const jstring &pattern, const std::vector<jstring> &args)
{
	jstring out;
	size_t next = 0;
	for (size_t i = 0; i < pattern.size(); i++)
	{
		char16_t c = pattern[i];
		if (c != u'%' || i + 1 >= pattern.size())
		{
			out += c;
			continue;
		}
		size_t j = i + 1;
		if (pattern[j] == u'%')
		{
			out += u'%';
			i = j;
			continue;
		}
		// %n$s
		size_t index = next;
		size_t k = j;
		size_t num = 0;
		while (k < pattern.size() && pattern[k] >= u'0' && pattern[k] <= u'9')
			num = num * 10 + (pattern[k++] - u'0');
		if (k > j && k < pattern.size() && pattern[k] == u'$')
		{
			index = num - 1;
			j = k + 1;
		}
		else
			next++;
		// skip flags/width like %.2f
		while (j < pattern.size() && (pattern[j] == u'.' || (pattern[j] >= u'0' && pattern[j] <= u'9')))
			j++;
		if (j >= pattern.size())
		{
			out += pattern.substr(i);
			break;
		}
		if (index < args.size())
			out += args[index];
		i = j;
	}
	return out;
}

jstring Language::translate(const jstring &key, const std::vector<jstring> &args) const
{
	return format(getElement(key), args);
}

jstring Language::translateName(const jstring &key) const
{
	auto it = elements.find(key + u".name");
	return it != elements.end() ? it->second : jstring();
}

jstring Language::getElement(const jstring &elementId) const
{
	auto it = elements.find(elementId);
	if (it != elements.end())
		return it->second;
	return elementId;
}

jstring Language::getElementName(const jstring &elementId) const
{
	return getElement(elementId + u".name");
}

jstring Language::getElementDesc(const jstring &elementId) const
{
	return getElement(elementId + u".desc");
}
