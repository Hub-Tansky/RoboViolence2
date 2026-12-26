#include "ServerText.h"

#include "Paths.h"

#include <cstdio>
#include <cstring>

namespace servertext
{
	static const char PREFIX[] = "lang_server_";
	static lang::Catalog g_english;
	static bool g_triedEnglish = false; // a failed load isn't retried: the fallbacks are then the keys

	void setEnglish(const lang::Catalog& english)
	{
		g_english = english;
		g_triedEnglish = true;
	}

	static const lang::Catalog& english()
	{
		if (!g_triedEnglish)
		{
			g_triedEnglish = true;
			lang::load(bv2::contentFile("main/languages/"), "", g_english);
		}
		return g_english;
	}

	template <size_t N>
	static void put(char (&field)[N], const std::string& text)
	{
		std::snprintf(field, N, "%s", text.c_str());
	}

	net_svcl_text make(const char* key, const lang::Args& args)
	{
		net_svcl_text msg = {};
		std::memset(&msg, 0, sizeof(msg));
		put(msg.key, key);
		if (args.size() > 0)
		{
			put(msg.arg0Name, args[0].first);
			put(msg.arg0Value, args[0].second);
		}
		if (args.size() > 1)
		{
			put(msg.arg1Name, args[1].first);
			put(msg.arg1Value, args[1].second);
		}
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

	template <size_t N>
	static void append(std::vector<char>& out, const char (&field)[N])
	{
		out.insert(out.end(), field, field + N);
	}

	template <size_t N>
	static const char* take(const char* wire, char (&field)[N])
	{
		std::memcpy(field, wire, N);
		field[N - 1] = '\0';
		return wire + N;
	}

	std::vector<char> write(const net_svcl_text& msg)
	{
		std::vector<char> out;
		append(out, msg.key);
		append(out, msg.arg0Name);
		append(out, msg.arg0Value);
		append(out, msg.arg1Name);
		append(out, msg.arg1Value);
		append(out, msg.fallback);
		return out;
	}

	void read(const char* wire, net_svcl_text& msg)
	{
		wire = take(wire, msg.key);
		wire = take(wire, msg.arg0Name);
		wire = take(wire, msg.arg0Value);
		wire = take(wire, msg.arg1Name);
		wire = take(wire, msg.arg1Value);
		take(wire, msg.fallback);
	}
}
