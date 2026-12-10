// The in-game HUD (ROBO-262, round 7 S13/S14, match-and-editor.js hudScreen): no frames, outlined text over the game.
// Scores top-left, the match menu hint top-right, health, counters and bars bottom-right, the event feed and chat
// beside the minimap (Game::renderMiniMap). Lengths are 1080p mock-up pixels times R, on the whole grid.

#include "Client.h"
#include "Lang.h"
#include "HudText.h"
#include "KeyManager.h"
#include "UiGrid.h"
#include "UiKit.h"
#include <algorithm>
#include <string>

namespace
{
	namespace k = ui::kit;

	void digits(const char* s, float x, float y, float size, const k::Colour& c = k::INK, k::Align a = k::LEFT)
	{
		k::text(s, x, y, size, k::HEADING, c, a, true);
	}

	// A label and a thin bar under it, filled by fraction
	void bar(const char* label, float fraction, float x, float y)
	{
		const float R = k::R;
		k::text(label, x - R, y - 12 * R, 22 * R, k::BODY, k::INK, k::LEFT, true);
		k::flat(x, y + 16 * R, 179 * R, 9 * R, k::OUTLINE, .85f);
		k::flat(x + R, y + 17 * R, 177 * R * std::max(0.f, std::min(1.f, fraction)), 7 * R, k::INK);
	}

	// An item counter: the icon (the art pack's, else the old texture) and the count right-aligned at right
	void counter(const char* icon, unsigned int fallback, int count, float right, float y, float size)
	{
		const float R = k::R;
		const unsigned int tex = k::texture(icon);
		k::image(tex ? tex : fallback, right - 103 * R, y + R, 46 * R, 46 * R, count > 0 ? 1.f : .5f);
		digits(CString("%i", count).s, right, y, size, count > 0 ? k::INK : k::DIM, k::RIGHT);
	}
	// A chat or event line, outlined (k::text keeps colour codes out of the outline). The TTF fonts draw the old
	// bitmap font's team marks as braces, so they go (ui::withoutTeamMarks, ROBO-310).
	void feedLine(const char* s, float x, float y, float size, k::Face face, bool event = false)
	{
		k::text(ui::withoutTeamMarks(s, event).c_str(), x, y, size, face, k::INK, k::LEFT, true);
	}
} // namespace

CString Client::respawnLine()
{
	Player* p = game->thisPlayer;
	if (!p || p->status != PLAYER_STATUS_DEAD || p->spawnRequested || (p->teamID != PLAYER_TEAM_BLUE && p->teamID != PLAYER_TEAM_RED))
		return "";
	if (p->timeToSpawn > 0)
		return CString("%s", lang::format(gameVar.lang_spawnIn.s, {{"minutes", std::to_string(((int)p->timeToSpawn + 1) / 60)}, {"seconds", CString("%02i", (int)(p->timeToSpawn + 1) % 60).s}}).c_str());
	if (!gameVar.sv_forceRespawn)
		return CString("%s", lang::format(lang::tr("lang_hud_pressToSpawn"), {{"key", keyManager.getKeyName(gameVar.k_shoot).s}}).c_str());
	return "";
}

void Client::renderHud()
{
	const float R = k::R, W = ui::gridWidth();
	Player* p = game->thisPlayer;
	ui::pushOrtho(ui::ANCHOR_LEFT);
	glPushAttrib((GLbitfield)GL_ENABLE_BIT | (GLbitfield)GL_CURRENT_BIT);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	//--- Scores top-left: the time left, then the teams with the player's own first and marked
	const float sx = 55 * R, sy = 48 * R;
	digits(CString("%01i:%02i", (int)((game->gameTimeLeft + 1) / 60), (int)(game->gameTimeLeft + 1) % 60).s, sx, sy, 56 * R);
	if (game->gameType == GAME_TYPE_CTF || game->gameType == GAME_TYPE_TDM)
	{
		const bool ctf = game->gameType == GAME_TYPE_CTF;
		const int limit = ctf ? gameVar.sv_winLimit : gameVar.sv_scoreLimit;
		const int blue = ctf ? game->blueWin : game->blueScore, red = ctf ? game->redWin : game->redScore;
		const bool redFirst = p && p->teamID == PLAYER_TEAM_RED;
		for (int row = 0; row < 2; ++row)
		{
			const bool isRed = (row == 0) == redFirst;
			const float y = sy + (65.f + (float)row * 48) * R;
			if (row == 0 && p && (p->teamID == PLAYER_TEAM_BLUE || p->teamID == PLAYER_TEAM_RED))
				k::flat(sx - 14 * R, y, 4 * R, 37 * R, k::AMBER);
			k::image(isRed ? tex_redFlag : tex_blueFlag, sx, y, 37 * R, 37 * R);
			digits(CString("%i / %i", isRed ? red : blue, limit).s, sx + 53 * R, y - 6 * R, 43 * R);
		}
	}
	else if (game->gameType == GAME_TYPE_DM && p)
	{
		Player* leader = p;
		for (int i = 0; i < MAX_PLAYER; ++i)
			if (Player* other = game->players[i]; other && other->teamID != PLAYER_TEAM_SPECTATOR && other->score > leader->score)
				leader = other;
		digits(CString("%i", p->score).s, sx, sy + 58 * R, 45 * R);
		k::text(lang::tr("lang_hud_yourScore"), sx + 65 * R, sy + 66 * R, 24 * R, k::BODY, k::INK, k::LEFT, true);
		digits(CString("%i", leader->score).s, sx, sy + 106 * R, 45 * R);
		k::text(lang::format(lang::tr("lang_hud_leader"), {{"player", leader->name.s}}).c_str(), sx + 65 * R, sy + 114 * R, 24 * R, k::BODY, k::INK, k::LEFT, true);
	}
	else if (game->gameType == GAME_TYPE_SND)
		digits(CString("%01i:%02i", (int)((game->roundTimeLeft + 1) / 60), (int)(game->roundTimeLeft + 1) % 60).s, sx, sy + 58 * R, 45 * R);

	//--- The match menu hint top-right, until the first match ends
	const float right = W - 56 * R;
	if (gameVar.cl_matchMenuHint && !showMenu)
	{
		const float w = k::text(lang::tr("lang_options_matchMenu"), right, 62 * R, 24 * R, k::BODY, k::INK, k::RIGHT, true);
		digits(keyManager.getKeyName(gameVar.k_menuAccess).s, right - w - 13 * R, 54 * R, 34 * R, k::INK, k::RIGHT);
	}

	//--- Health, counters and bars bottom-right
	if (p && p->status == PLAYER_STATUS_ALIVE)
	{
		// the health block sits 45 px right of the mock-up, nearer the counters, its number 30% smaller (owner
		// playtest, ROBO-310); the bars below keep pos
		const float top = 809 * R, pos = right - 260 * R, hx = pos + 45 * R;
		const int health = std::max(0, (int)std::lround(p->life * 100));
		const k::Colour& ink = health > 50 ? k::INK : k::AMBER;
		digits(CString("%i%%", health).s, hx + 21 * R, top + 15 * R, 34 * R, ink, k::CENTRE);
		k::text(lang::tr("lang_hud_health"), hx - 9 * R, top + 49 * R, 22 * R, k::BODY, k::INK, k::LEFT, true);
		k::flat(hx + 7 * R, top + 83 * R, 19 * R, 131 * R, k::OUTLINE, .82f);
		if (p->life >= .25f || blink < .25f) // below 25% the bar blinks at 2 Hz
			k::flat(hx + 10 * R, top + (86 + 125 * (1 - p->life)) * R, 13 * R, 125 * p->life * R, ink);

		// the shotgun shells only while holding it, as before
		if (p->weapon && p->weapon->weaponID == WEAPON_SHOTGUN && gameVar.sv_enableShotgunReload)
			counter("textures/ui/counter-shell", tex_shotgunLeft, 6 - p->weapon->shotInc, right, top + R, 54 * R);
		counter("textures/ui/counter-grenade", tex_grenadeLeft, p->nbGrenadeLeft, right, top + 48 * R, 42 * R);
		if (gameVar.sv_enableMolotov)
			counter("textures/ui/counter-molotov", tex_molotovLeft, p->nbMolotovLeft, right, top + 95 * R, 42 * R);

		// the heat bar only with the chaingun (blinking once overheated), the reload bar while anything reloads
		if (p->weapon && p->weapon->weaponID == WEAPON_CHAIN_GUN && (!p->weapon->overHeated || blink < .25f))
			bar(lang::tr("lang_hud_chaingunHeat"), p->weapon->chainOverHeat, pos + 80 * R, top + 158 * R);
		float reload = -1;
		if (p->weapon && p->weapon->currentFireDelay > 0 && p->weapon->fireDelay >= 1.0f)
			reload = 1 - p->weapon->currentFireDelay / p->weapon->fireDelay;
		else if (p->grenadeDelay > 0)
			reload = 1 - p->grenadeDelay / gameVar.weapons[WEAPON_GRENADE]->fireDelay;
		else if (p->weapon && p->weapon->weaponID == WEAPON_SHOTGUN && p->weapon->currentFireDelay > 0)
			reload = 1 - p->weapon->currentFireDelay / 3;
		else if (p->meleeDelay > 0 && p->meleeWeapon)
			reload = 1 - p->meleeDelay / p->meleeWeapon->fireDelay;
		if (reload >= 0)
			bar(lang::tr("lang_hud_reload"), reload, pos + 80 * R, top + 204 * R);
	}

	//--- The respawn line; the match menu shows it under its title instead
	CString respawn = respawnLine();
	if (!showMenu && !respawn.isNull())
		k::text(respawn.s, W / 2, 300 * R, 49 * R, k::HEADING, k::INK, k::CENTRE, true);
	if (gameVar.sv_autoBalance && autoBalanceTimer > 0 && blink < .25f)
		k::text(lang::trn("lang_autobalanceIn", (long)autoBalanceTimer).c_str(), W / 2, 48 * R, 43 * R, k::HEADING, k::AMBER, k::CENTRE, true);

	//--- Chat, then the event feed above it, right of the minimap, newest at the bottom
	const float fx = 331 * R, chatSize = (float)gameVar.r_chatTextSize * R, eventSize = (float)gameVar.r_eventTextSize * R;
	float y = 986 * R;
	if (chatting.haveFocus())
	{
		float textTop = 0;
		const float w = k::text(isChattingTeam ? lang::tr("lang_hud_team") : lang::tr("lang_hud_all"), fx, y + 42 * R, chatSize, k::BODY, k::AMBER, k::LEFT, true);
		const float lineHeight = k::bind(k::BODY, chatSize, y + 42 * R, textTop);
		glColor3f(1, 1, 1);
		chatting.print(lineHeight, fx + w, textTop, 0);
	}
	for (int i = (int)chatMessages.size() - 1; i >= 0; --i, y -= chatSize * 1.42f)
		feedLine(chatMessages[i].message.s, fx, y, chatSize, k::BODY);
	if (!chatMessages.empty())
		y -= 22 * R;
	if (gameVar.r_showEventText)
		for (int i = (int)eventMessages.size() - 1; i >= 0; --i, y -= eventSize * 1.42f)
			feedLine(eventMessages[i].message.s, fx, y, eventSize, k::BODY_STRONG, true);

	glPopAttrib();
	ui::popOrtho();
}
