#include "util/MojangSkin.h"

#ifdef _WIN32

#include <windows.h>
#include <winhttp.h>

#include <iostream>

namespace
{
	std::wstring widen(const std::string &s)
	{
		return std::wstring(s.begin(), s.end());
	}

	// GET по https, тело ответа. пусто при ошибке или коде не 200
	std::vector<byte_t> httpsGet(const std::string &host, const std::string &path)
	{
		std::vector<byte_t> body;
		HINTERNET session = WinHttpOpen(L"Mozilla/5.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
		if (!session)
			return body;
		WinHttpSetTimeouts(session, 8000, 8000, 10000, 10000);
		HINTERNET connect = WinHttpConnect(session, widen(host).c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
		HINTERNET request = connect ? WinHttpOpenRequest(connect, L"GET", widen(path).c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr;
		if (request && WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && WinHttpReceiveResponse(request, nullptr))
		{
			DWORD status = 0, size = sizeof(status);
			WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX);
			if (status == 200)
			{
				DWORD avail = 0;
				while (WinHttpQueryDataAvailable(request, &avail) && avail > 0)
				{
					size_t old = body.size();
					body.resize(old + avail);
					DWORD read = 0;
					if (!WinHttpReadData(request, body.data() + old, avail, &read))
					{
						body.clear();
						break;
					}
					body.resize(old + read);
				}
			}
		}
		if (request)
			WinHttpCloseHandle(request);
		if (connect)
			WinHttpCloseHandle(connect);
		WinHttpCloseHandle(session);
		return body;
	}

	// значение строкового поля "key":"value" (без разбора всего JSON: ответы Mojang простые)
	std::string jsonString(const std::string &json, const std::string &key)
	{
		std::string pattern = "\"" + key + "\"";
		size_t k = json.find(pattern);
		if (k == std::string::npos)
			return {};
		size_t q1 = json.find('"', json.find(':', k + pattern.size()) + 1);
		size_t q2 = q1 == std::string::npos ? q1 : json.find('"', q1 + 1);
		if (q1 == std::string::npos || q2 == std::string::npos)
			return {};
		return json.substr(q1 + 1, q2 - q1 - 1);
	}

	std::string base64Decode(const std::string &in)
	{
		static const std::string chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
		std::string out;
		int val = 0, bits = -8;
		for (char c : in)
		{
			size_t p = chars.find(c);
			if (p == std::string::npos)
				continue;
			val = (val << 6) + static_cast<int>(p);
			bits += 6;
			if (bits >= 0)
			{
				out.push_back(static_cast<char>((val >> bits) & 0xFF));
				bits -= 8;
			}
		}
		return out;
	}

	std::string text(const std::vector<byte_t> &b)
	{
		return std::string(reinterpret_cast<const char *>(b.data()), b.size());
	}
}

namespace MojangSkin
{
	std::vector<byte_t> fetch(const std::string &name)
	{
		std::string profile = text(httpsGet("api.mojang.com", "/users/profiles/minecraft/" + name));
		std::string id = jsonString(profile, "id");
		if (id.empty())
		{
			std::cerr << "[Skin] No Mojang profile for " << name << std::endl;
			return {};
		}
		std::string session = text(httpsGet("sessionserver.mojang.com", "/session/minecraft/profile/" + id));
		std::string textures = base64Decode(jsonString(session, "value"));
		size_t skin = textures.find("\"SKIN\"");
		if (skin == std::string::npos)
			return {};
		std::string url = jsonString(textures.substr(skin), "url");
		size_t hostStart = url.find("://");
		if (hostStart == std::string::npos)
			return {};
		hostStart += 3;
		size_t pathStart = url.find('/', hostStart);
		if (pathStart == std::string::npos)
			return {};
		std::vector<byte_t> png = httpsGet(url.substr(hostStart, pathStart - hostStart), url.substr(pathStart));
		std::cerr << "[Skin] " << name << ": " << png.size() << " bytes from Mojang" << std::endl;
		return png;
	}
}

#else

namespace MojangSkin
{
	std::vector<byte_t> fetch(const std::string &)
	{
		return {};
	}
}

#endif
