// S01 Welcome (ROBO-263): menu-screens.js welcomeScreen. Static text, so the page draws it all in Paint.

#include "CWelcome.h"
#include "GameVar.h"
#include "KeyManager.h"
#include "MouseGlyph.h"
#include "CMainTab.h"
#include "Scene.h"
#include "UiKit.h"
#include <algorithm>
#include <string>

extern Scene* scene;

namespace
{
	namespace k = ui::kit;

	// Draws s in lines no wider than w, from y down; returns the y under the last line
	float wrap(const char* s, float x, float y, float w, float size, const k::Colour& c)
	{
		std::string line, word;
		const std::string text = std::string(s) + ' ';
		for (char ch : text)
		{
			if (ch != ' ')
			{
				word += ch;
				continue;
			}
			const std::string next = line.empty() ? word : line + ' ' + word;
			if (!line.empty() && k::textWidth(next.c_str(), size) > w)
			{
				k::text(line.c_str(), x, y, size, k::BODY, c);
				y += size * 1.25f;
				line = word;
			}
			else
				line = next;
			word.clear();
		}
		k::text(line.c_str(), x, y, size, k::BODY, c);
		return y + size * 1.25f;
	}

	void block(float x, float y, float w, float h, const char* title)
	{
		const float R = k::R;
		k::plate(x, y, w, h, k::PANEL, &k::STEEL, .93f);
		k::text(title, x + 24 * R, y + 17 * R, 37 * R, k::HEADING);
		k::line(x + 24 * R, y + 62 * R, x + w - 24 * R);
	}

	// A key chip as wide as its name; Mouse1, Mouse2 and Mouse3 show the art pack's mouse pictograms (ROBO-314)
	float keyChip(int key, float x, float y, float minW)
	{
		const float R = k::R, h = 32 * R;
		const CString name = keyManager.getKeyName(key);
		const char* glyph = ui::mouseGlyph(name.s);
		if (glyph && k::texture((std::string("textures/ui/") + glyph).c_str()))
		{
			const float w = std::max(minW, h * 1.2f), s = h * .9f;
			k::chip("", x, y, w, h, k::NORMAL);
			k::glyph(glyph, x + (w - s) / 2, y + (h - s) / 2, s);
			return w;
		}
		const float w = std::max(minW, k::textWidth(name.s, 22 * R, k::BODY_STRONG) + 20 * R);
		k::chip(name.s, x, y, w, h, k::NORMAL);
		return w;
	}
} // namespace

CWelcome::CWelcome(CControl* parent, CControl* alignTo)
{
	using k::u;
	instance = new CControl(parent, CVector2i(0, 0), CVector2i(k::pageWidth(), k::PAGE_H), "", this, "FRAME", alignTo, CONTROL_SNAP_BOTTOM);
	instance->noFill = true;
	instance->scrolls = false;
	btn_start = new CControl(parent, CVector2i(0, 0), CVector2i(u(198), u(55)), "Start playing", this, "BUTTON");
	btn_start->look = CControl::LOOK_PRIMARY;
	action = btn_start;
	originalY = instance->localPos[1];
}

void CWelcome::Click(CControl* control)
{
	if (control != btn_start)
		return;
	scene->mainTab->showBrowser();
}

void CWelcome::Paint(CControl* control)
{
	if (control != instance)
		return;
	const float R = k::R, x = (float)control->pos[0], y = (float)control->pos[1], w = (float)control->size[0];
	k::pageTitle("Welcome", "Learn the controls and choose a game mode before you join a match.", x, y);

	//--- How to play: the real bindings, so a rebound key shows as bound
	block(x, y + 167 * R, 950 * R, 553 * R, "How to play");
	const float lx = x + 24 * R, ly = y + 245 * R;
	k::text("Move and fight", lx, ly, 33 * R, k::HEADING);
	wrap("Aim with the mouse. Your Robo rolls independently of the direction you are aiming, so strafe, retreat, and lead moving targets.", lx, ly + 43 * R, 902 * R, 24 * R, k::DIM);
	const struct
	{
		int GameVar::* key;
		const char* label;
		const char* help;
	} rows[6] = {{nullptr, "Move", "Arrow keys also work."},
				 {&GameVar::k_shoot, "Fire weapon", "Fire your primary weapon. Hold for automatic weapons."},
				 {&GameVar::k_throwGrenade, "Throw grenade", "Throw a grenade when one is available."},
				 {&GameVar::k_throwMolotov, "Throw Molotov", "Throw a Molotov when one is available."},
				 {&GameVar::k_melee, "Use secondary ability", "Use knives, shield or your selected secondary ability."},
				 {&GameVar::k_pickUp, "Pick up weapon", "Pick up a nearby weapon from the ground."}};
	for (int i = 0; i < 6; ++i)
	{
		const int col = i % 2, row = i / 2;
		const float rx = lx + (float)(col * 456) * R, ry = ly + (float)(132 + row * 104) * R;
		float offset = 102 * R;
		if (!rows[i].key)
		{
			const int move[4] = {gameVar.k_moveUp, gameVar.k_moveLeft, gameVar.k_moveDown, gameVar.k_moveRight};
			float at = rx;
			for (int key : move)
				at += keyChip(key, at, ry + R, 29 * R) + 5 * R;
			offset = std::max(144 * R, at - rx + 10 * R);
		}
		else
			offset = std::max(offset, keyChip(gameVar.*rows[i].key, rx, ry + R, 38 * R) + 12 * R);
		k::text(rows[i].label, rx + offset, ry, 32 * R, k::HEADING);
		wrap(rows[i].help, rx + offset, ry + 37 * R, 434 * R - offset, 22 * R, k::DIM);
	}

	//--- Game modes
	const float mx = x + 974 * R, mw = w - 974 * R;
	block(mx, y + 167 * R, mw, 553 * R, "Game modes");
	const char* modes[3][2] = {{"Capture the flag", "Take the enemy flag back to your own flag pod. Your own flag must be home to score."},
							   {"Team deathmatch", "Red and blue race to the score limit. Work angles together and avoid friendly clustering."},
							   {"Free for all", "Every other player is an enemy. The first player to the score limit wins."}};
	for (int i = 0; i < 3; ++i)
	{
		const float my = ly + (float)(i * 144) * R;
		k::text(modes[i][0], mx + 24 * R, my, 34 * R, k::HEADING);
		wrap(modes[i][1], mx + 24 * R, my + 45 * R, mw - 48 * R, 24 * R, k::DIM);
		if (i < 2)
			k::line(mx + 24 * R, my + 118 * R, mx + mw - 24 * R);
	}
}
