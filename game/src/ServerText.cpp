#include "ServerText.h"

#include "Paths.h"

#include <cstdio>
#include <cstring>

namespace servertext
{
	static const char PREFIX[] = "lang_server_";
	static lang::Catalog g_english;
	static bool g_haveEnglish = false;

	void setEnglish(const lang::Catalog& english)
	{
		g_english = english;
		g_haveEnglish = true;
	}

	static const lang::Catalog& english()
	{
		if (!g_haveEnglish)
			g_haveEnglish = lang::load(bv2::contentFile("main/languages/"), "", g_english);
		return g_english;
	}

	template <size_t N>
	static void put(char (&field)[N], const std::string& text)
	{
		std::snprintf(field, N, "%s", text.c_str());
	}

	net_svcl_text make(const char* key, const lang::Args& args)
	{
		net_svcl_text msg;
		std::memset(&msg, 0, sizeof(msg));
		put(msg.key, key);
		if (args.size() > 0)
			put(msg.arg0Name, args[0].first), put(msg.arg0Value, args[0].second);
		if (args.size() > 1)
			put(msg.arg1Name, args[1].first), put(msg.arg1Value, args[1].second);
		const auto it = english().texts.find(key);
		put(msg.fallback, lang::format(it == english().texts.end() ? key : it->second, args));
		return msg;
	}

	std::string render(const net_svcl_text& msg)
	{
		const char* text = std::strncmp(msg.key, PREFIX, sizeof(PREFIX) - 1) == 0 ? lang::find(msg.key) : nullptr;
		if (!text)
			return msg.fallback;
		lang::Args args;
		if (msg.arg0Name[0])
			args.push_back({msg.arg0Name, msg.arg0Value});
		if (msg.arg1Name[0])
			args.push_back({msg.arg1Name, msg.arg1Value});
		return lang::format(text, args);
	}
}
