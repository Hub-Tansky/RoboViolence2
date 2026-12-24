// ROBO-322: server texts travel as a language key, arguments and an English fallback (game/src/ServerText.h); the
// client shows its own language's text and falls back to the carried English for a key it doesn't know.
#include "Helper.h"
#include "Lang.h"
#include "PacketCheck.h"
#include "ServerText.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

int main()
{
	int failures = 0;
	auto check = [&](bool ok, const char* what)
	{ if (!ok) std::printf("FAIL %s\n", what), ++failures; };

	const std::string pot = "msgctxt \"lang_server_kickedWeapon\"\nmsgid \"{player} was kicked for an invalid weapon\"\nmsgstr \"\"\n\n"
							"msgctxt \"lang_server_maxPing\"\nmsgid \"Ping too high, moved to spectators\"\nmsgstr \"\"\n\n"
							"msgctxt \"lang_quit\"\nmsgid \"Quit\"\nmsgstr \"\"\n";
	lang::Catalog english;
	check(lang::parsePo(pot, english, 0, true), "English parses");
	servertext::setEnglish(english);

	// The server side: key, args and the English text with the args filled in
	net_svcl_text msg = servertext::make("lang_server_kickedWeapon", {{"player", "\x04Red{x}"}});
	check(std::strcmp(msg.key, "lang_server_kickedWeapon") == 0, "key");
	check(std::strcmp(msg.arg0Name, "player") == 0 && std::strcmp(msg.arg0Value, "\x04Red{x}") == 0 && !msg.arg1Name[0], "args");
	check(std::strcmp(msg.fallback, "\x04Red{x} was kicked for an invalid weapon") == 0, "English fallback filled in");

	// A long player name is cut to its field, still terminated
	net_svcl_text longName = servertext::make("lang_server_kickedWeapon", {{"player", std::string(100, 'n')}});
	check(std::strlen(longName.arg0Value) == sizeof(longName.arg0Value) - 1, "value cut to its field");

	// The wire check takes the message and terminates every string field
	std::vector<char> out;
	check(packet::checkServerMessage((char*)&msg, sizeof(msg), NET_SVCL_TEXT, out), "check passes");
	check(!packet::checkServerMessage((char*)&msg, sizeof(msg) - 1, NET_SVCL_TEXT, out), "wrong size dropped");
	// No GAME_VERSION bump (ADR ROBO-322): a client without a rule for a type drops it, as clients before this one do
	check(!packet::checkServerMessage((char*)&msg, sizeof(msg), 999, out), "unknown type dropped");
	net_svcl_text open;
	std::memset(&open, 'A', sizeof(open));
	check(packet::checkServerMessage((char*)&open, sizeof(open), NET_SVCL_TEXT, out), "unterminated text accepted");
	net_svcl_text terminated;
	std::memcpy(&terminated, out.data(), sizeof(terminated));
	check(std::strlen(terminated.key) < sizeof(terminated.key) && std::strlen(terminated.fallback) < sizeof(terminated.fallback) && std::strlen(terminated.arg1Value) < sizeof(terminated.arg1Value), "and terminated");

	// Field by field: write gives the netPacket.h layout's bytes, read gives the message back, terminated
	std::vector<char> wire = servertext::write(msg);
	check(wire.size() == sizeof(net_svcl_text) && std::memcmp(wire.data(), &msg, sizeof(msg)) == 0, "write: field order and size");
	net_svcl_text back;
	servertext::read(wire.data(), back);
	check(std::memcmp(&back, &msg, sizeof(msg)) == 0, "read: round trip");
	servertext::read((const char*)&open, back);
	check(std::strlen(back.arg0Name) == sizeof(back.arg0Name) - 1 && std::strlen(back.fallback) == sizeof(back.fallback) - 1, "read terminates");

	// The client side: its own language's text with the args; a placeholder in a value isn't filled in again
	lang::Catalog polish = english;
	check(lang::parsePo("msgctxt \"lang_server_kickedWeapon\"\nmsgid \"x\"\nmsgstr \"{player} wyrzucony za niedozwoloną broń\"\n",
						polish, 0),
		  "Polish parses");
	lang::use(polish);
	check(servertext::render(msg).rfind("\x04Red{x} wyrzucony", 0) == 0, "translated, args filled in once");

	// A key this client lacks (a newer server) or one outside lang_server_ shows the carried English
	net_svcl_text unknown = msg;
	std::snprintf(unknown.key, sizeof(unknown.key), "%s", "lang_server_newThing");
	check(servertext::render(unknown) == msg.fallback, "unknown key: fallback");
	std::snprintf(unknown.key, sizeof(unknown.key), "%s", "lang_quit");
	check(servertext::render(unknown) == msg.fallback, "not a server key: fallback");

	// An untranslated key shows English from the client's own en.pot
	net_svcl_text ping = servertext::make("lang_server_maxPing");
	check(servertext::render(ping) == "Ping too high, moved to spectators", "untranslated: English");

	// ROBO-132: a text over CString's 512-byte format buffer keeps its length
	check(textColorLess(std::string(600, 'x').c_str()).len() == 600, "textColorLess on 600 bytes");

	if (!failures)
		std::printf("ok: server_text\n");
	return failures ? 1 : 0;
}
