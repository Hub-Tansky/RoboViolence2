# ROBO-150: Players report by email from the match menu; the game sends nothing

- Status: Accepted
- Date: 2026-12-31
- Affects: `game/src/PlayerReport.h`, `game/src/ReportScreen.h`, `game/src/Client.cpp`, `engine/zeven/include/dkw.h`; rv2-docs style guide section 12

## Context
- Stores that list online games ask for a way to report players and content, and for visible rules.
- The project has no accounts, no moderation service and one maintainer.

## Decision
- The open match menu shows **Report a player**, and that dialog opens the **Player rules** (one place for them, owner, 2026-12-31). A report is a draft in the player's own mail app (`mailto:`), to one fixed address with one fixed subject. **Copy address** and **Copy details** cover webmail and a machine with no mail app.
- A draft holds the chosen name or none, the reporter's nickname, server name, map and UTC time, copied when the dialog opens. No IP address, slot, port, chat or roster, and nothing goes out by itself.
- Nobody is chosen until the player picks a row, and a player who leaves stays on the list.
- `PlayerReport` (text, link, focus and choices) is plain C++ and tested without a window. `ReportScreen` draws and reads input itself, because `CControl` has no keyboard focus, scrolling list or modal layer.
- `dkw` opens the URL and sets the clipboard through SDL, never through a shell. During an autotest the game prints the text instead.

## Consequences
- The developer sees the sender's email address; the dialog says so, and the privacy policy covers it.
- SDL reports only that the system took the link, so the dialog never claims that an email was opened or sent.
- Names are what players typed. Bots are listed too: a player can type the bot tag.
- The game's fonts have no curly quotes, so the texts use straight ones.
- Client only: no protocol or server change. Muting chat is ROBO-503.
- Rejected: a report packet to the server (servers are run by anyone, and logs would hold the reports); a web form (a new service that stores personal data).
