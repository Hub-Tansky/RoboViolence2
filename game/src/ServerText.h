// Server texts players see (ROBO-322): sent as a language key, at most two arguments and the server's English, so
// each client shows its own language's text (docs/decisions/ROBO-322-server-texts-as-keys.md).
#pragma once
#include "Lang.h"
#include "netPacket.h"

#include <string>

namespace servertext
{
	// The English catalog make() fills fallbacks from; without one, make() loads main/languages/en.pot
	void setEnglish(const lang::Catalog& english);
	// The message for key (a lang_server_* key of en.pot) with args; fields are cut to their size and terminated
	net_svcl_text make(const char* key, const lang::Args& args = lang::Args());
	// What a client shows (fields terminated, as checkServerMessage leaves them): its catalog's text of the key with
	// the args, or the carried English for a key it lacks or one outside lang_server_
	std::string render(const net_svcl_text& msg);
}
