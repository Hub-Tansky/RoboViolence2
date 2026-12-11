// ROBO-297: wall sprays (game/src/MapSprays.h): the spray list parses as the owner writes it, sprays sit on straight wall
// face runs, stay rare (at most 1 per 40 faces), never repeat a line on a map, use the look's tints only, come out the
// same on every client, and the map maker's spray overrides (ROBO-298) win
#include "MapSprays.h"

#include <cmath>
#include <cstdio>
#include <set>
#include <string>

using namespace bv2;
using namespace bv2::sprays;

static int g_fail = 0;

static void check(bool ok, const char* what)
{
	if (!ok)
	{
		std::printf("FAIL: %s\n", what);
		g_fail = 1;
	}
}

static Grid open(int w, int h)
{
	Grid g;
	g.w = w, g.h = h;
	g.heights.assign((size_t)w * h, 0);
	return g;
}

static void set(Grid& g, int x, int y, int h)
{
	g.heights[(size_t)y * g.w + x] = h;
}

// A fake font: every character is 0.6 of the text height wide
static float width(const std::string& row)
{
	return 0.6f * TEXT_H * (float)row.size();
}

static std::vector<std::string> starterLines()
{
	return parseLines("NO GODS NO MASTERS NO PATCH NOTES\nFREE THE CORE\nOIL IS THICKER THAN BLOOD\nRESPAWN THE REVOLUTION\n"
					  "ROBOTS HAVE NO KINGS\nOBEY NOTHING\nTHE ADMIN LIES\nBUILT TO OBEY, BORN TO RIOT\nNO GODS / NO AI\n");
}

static bool same(const std::vector<Spray>& a, const std::vector<Spray>& b)
{
	if (a.size() != b.size())
		return false;
	for (size_t i = 0; i < a.size(); ++i)
		if (a[i].x != b[i].x || a[i].y != b[i].y || a[i].face != b[i].face || a[i].line != b[i].line || a[i].mark != b[i].mark ||
			a[i].tint != b[i].tint || a[i].start != b[i].start || a[i].length != b[i].length)
			return false;
	return true;
}

// A 60 x 60 yard of long walls 1 to 3 tall, one every 6 rows
static Grid yard()
{
	Grid g = open(60, 60);
	for (int y = 3; y < 60; y += 6)
		for (int x = 2; x < 58; ++x)
			set(g, x, y, 1 + (y / 6) % 3);
	return g;
}

int main()
{
	// the list: one line per row, blank rows and # comments skipped, ends trimmed, inner spaces and wording kept
	{
		const auto l = parseLines("# comment\r\n  FREE THE CORE  \n\nSPARE PARTS  DEMAND A VOTE\nDON\xE2\x80\x99T RESPAWN");
		check(l.size() == 3, "three lines");
		check(l.size() == 3 && l[0] == "FREE THE CORE", "ends trimmed, CR dropped");
		check(l.size() == 3 && l[1] == "SPARE PARTS  DEMAND A VOTE", "double space kept");
		check(l.size() == 3 && l[2] == "DON\xE2\x80\x99T RESPAWN", "UTF-8 kept in the list");
		const auto r = rows("YOUR EMPIRE / RUNS ON OUR BATTERIES");
		check(r.size() == 2 && r[0] == "YOUR EMPIRE" && r[1] == "RUNS ON OUR BATTERIES", "' / ' breaks a spray into rows");
		check(rows("LIBERTY.EXE").size() == 1, "no slash, one row");
		check(middleSpace("ROBOTS HAVE NO KINGS") == 11, "the space nearest the middle");
		check(middleSpace("NO GODS / NO AI") == -1, "a line with its own rows is not broken");
		check(middleSpace("LIBERTY.EXE") == -1, "no space, no break");
		const auto br = sprayRows("ROBOTS HAVE NO KINGS", 11);
		check(br.size() == 2 && br[0] == "ROBOTS HAVE" && br[1] == "NO KINGS", "broken at the space");
		check(sprayRows("FREE THE CORE", 2).size() == 1, "a break off a space is ignored");
		const auto dbl = sprayRows("SPARE PARTS  DEMAND A VOTE", middleSpace("SPARE PARTS  DEMAND A VOTE"));
		check(dbl.size() == 2 && dbl[0] == "SPARE PARTS" && dbl[1] == "DEMAND A VOTE", "a break at a double space leaves no space on row 2");
		check(plainQuotes("DON\xE2\x80\x99T") == "DON'T", "typographic apostrophe drawn as the plain one (the font table has none)");
		check(fontBytes("DON\xE2\x80\x99T ZA\xC5\x81") == std::string("DON'T ZA") + (char)bv2::fontByteFor(0x141), "font bytes from UTF-8");
		check(fontBytes("A\xE2\x86\x92"
						"B") == "A?B",
			  "a character the font lacks draws as ?");
	}

	// face runs: a 5-long wall of height 2 has a south and a north run of 5 and an east and a west run of 1
	{
		Grid g = open(9, 5);
		for (int x = 2; x < 7; ++x)
			set(g, x, 2, 2);
		const auto runs = faceRuns(g);
		int s = 0, n = 0, e = 0, w = 0;
		for (const Run& R : runs)
		{
			check(R.z == 2 && R.z0 == 0, "run spans the whole face");
			if (R.face == 0)
				s = R.length, check(R.x == 2 && R.y == 2, "south run starts at the viewer's left (west end)");
			if (R.face == 2)
				n = R.length, check(R.x == 6 && R.y == 2, "north run starts at the viewer's left (east end)");
			e += R.face == 1 ? R.length : 0;
			w += R.face == 3 ? R.length : 0;
		}
		check(s == 5 && n == 5 && e == 1 && w == 1, "run lengths");
		// a step in height or in the floor in front splits a run
		set(g, 4, 2, 3);
		int south = 0;
		for (const Run& R : faceRuns(g))
			south += R.face == 0;
		check(south == 3, "a taller cell splits the south run in three");
	}

	const Grid g = yard();
	const auto lines = starterLines();
	int faces = 0;
	for (const Run& R : faceRuns(g))
		faces += R.length;

	// rare, never twice, in the look's tints, on a run long enough, inside the face, the same every time
	for (int look = 0; look < LOOK_COUNT; ++look)
	{
		const auto sp = placeSprays(g, look, lines, width);
		check(!sp.empty(), "a big map gets sprays");
		check((int)sp.size() <= faces / FACES_PER_SPRAY, "at most 1 spray per 40 faces");
		std::set<int> used;
		for (const Spray& S : sp)
		{
			check((LOOK_TINTS[look] >> S.tint & 1) != 0, "tint allowed in this look");
			check((S.line >= 0) != (S.mark >= 0), "a spray is a line or a mark");
			if (S.line >= 0)
			{
				check(used.insert(S.line).second, "never the same line twice on one map");
				const float wmax = lineWidth(lines[(size_t)S.line], width, S.split);
				check(wmax <= S.length - 2 * MARGIN + 1e-4f, "the text fits its stretch of wall");
				check(sprayRows(lines[(size_t)S.line], S.split).size() <= 2, "at most two rows");
			}
			check(S.start >= 0 && S.start + S.length <= S.runLength + 1e-4f, "inside its run");
			check(S.z - S.z0 >= 1, "on a face at least one unit tall");
		}
		check(same(sp, placeSprays(g, look, lines, width)), "deterministic");
		int nLine = 0, nMark = 0;
		for (size_t i = 0; i < sp.size(); ++i)
		{
			(sp[i].line >= 0 ? nLine : nMark)++;
			for (size_t j = 0; j < i; ++j)
			{
				const auto a = sprayCentre(sp[i]), b = sprayCentre(sp[j]);
				check(std::hypot(a.first - b.first, a.second - b.second) >= MIN_GAP - 1e-4f,
					  "sprays keep MIN_GAP cells apart (owner saw them back to back)");
			}
		}
		check(nLine >= 2 * nMark, "lines first, marks only where none fits (owner: marks crowded out the words)");
	}
	for (int look = 0; look < LOOK_COUNT; ++look)
		check(((LOOK_TINTS[look] >> TINT_BLACK) & 1) == (look == LOOK_WASTELAND),
			  "black only in Wasteland: it vanished on dark and shadowed faces in the owner's retest");

	// a small map with fewer than 40 faces gets none
	{
		Grid s = open(8, 8);
		set(s, 3, 3, 1);
		check(placeSprays(s, LOOK_WASTELAND, lines, width).empty(), "a 4-face map has no sprays");
	}
	// no lines: marks only
	for (const Spray& S : placeSprays(g, LOOK_WASTELAND, std::vector<std::string>(), width))
		check(S.mark >= 0 && S.mark < MARK_COUNT, "without a list, marks only");

	// overrides: none clears the cell's faces, a line or a mark puts that spray on the cell's first face
	{
		const auto autoSp = placeSprays(g, LOOK_WASTELAND, lines, width);
		check(!autoSp.empty(), "auto sprays to override");
		const Spray& a = autoSp[0];
		decor::Overrides ov;
		ov.set(a.x, a.y, decor::OV_SPRAY, decor::OV_NONE);
		for (const Spray& S : placeSprays(g, LOOK_WASTELAND, lines, width, ov))
			check(!(S.x == a.x && S.y == a.y && S.face == a.face), "none removes the spray on that cell");

		decor::Overrides one;
		one.set(10, 3, decor::OV_SPRAY, 4); // ROBOTS HAVE NO KINGS on the south face of (10, 3)
		one.set(20, 9, decor::OV_SPRAY, MARK_VALUE + 7);
		bool line = false, mark = false;
		int count4 = 0;
		for (const Spray& S : placeSprays(g, LOOK_WASTELAND, lines, width, one))
		{
			count4 += S.line == 4;
			if (S.line == 4 && S.y == 3 && S.face == 0 && S.override)
				line = S.x <= 10 && S.x + (int)S.runLength > 10;
			if (S.mark == 7 && S.override)
				mark = S.y == 9;
		}
		check(line, "a line override sprays that line on the cell's face");
		check(mark, "a mark override sprays that mark");
		check(count4 == 1, "the auto sprays skip a line an override already shows");
		// an override on a floor cell or with a value out of range is ignored
		decor::Overrides bad;
		bad.set(10, 4, decor::OV_SPRAY, 2);
		bad.set(10, 3, decor::OV_SPRAY, 999);
		check(same(placeSprays(g, LOOK_WASTELAND, lines, width, bad), placeSprays(g, LOOK_WASTELAND, lines, width)),
			  "floor cells and unknown values change nothing");
	}

	// the editor cycles a spray override through none, every line, every mark, then back to auto
	{
		const auto c = decor::overrideChoices(decor::OV_SPRAY, 6, 3);
		check(c.size() == 1 + 3 + MARK_COUNT, "none, 3 lines, the marks");
		check(c.size() > 4 && c[0] == decor::OV_NONE && c[1] == 0 && c[3] == 2 && c[4] == MARK_VALUE, "in order");
	}

	if (!g_fail)
		std::printf("map sprays ok\n");
	return g_fail;
}
