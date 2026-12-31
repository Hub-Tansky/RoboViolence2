# Issue tracker: OpenBoard items

Work is tracked as `ROBO-NNN` items in OpenBoard on the owner's Mac ([ADR ROBO-480](../decisions/ROBO-480-backlog-in-openboard.md)). Use its MCP server, or `/Applications/OpenBoard.app/Contents/Helpers/openboard`. The rv2-docs [AGENTS.md](https://github.com/Hub-Tansky/rv2-docs/blob/main/AGENTS.md) § Work (OpenBoard) owns the rules: lanes, claims, types, labels, modules, notes. GitHub Issues here are only the public intake ([AGENTS.md](../../AGENTS.md#work-tracking)).

## When a skill says "publish to the issue tracker"

Create one item per ticket in the Backlog lane, with Context and Acceptance criteria in its notes. Link dependent items with `link_task` (`blocks`). Never one combined tickets file.

## When a skill says "fetch the relevant ticket"

`get_task` with the `ROBO-NNN` id. `#n` is the intake issue; search OpenBoard for its URL, `/issues/<n>`.

## Triage (GitHub intake)

`/triage` works on this repo's GitHub issues with `gh issue list/view/comment/edit --add-label/close`. For `ready-for-agent` and `ready-for-human`, the brief goes into a new item in Backlog (Context and Acceptance criteria), and the issue gets a comment naming its `ROBO-NNN`.

## Wayfinding operations

Used by `/wayfinder`. Map, tickets and answers live in OpenBoard, never in this repo or `.scratch/`. The parent link replaces the skill's labels. Neither maps nor tickets need a PR.

- **Map**: an item of type `task` in In Progress, titled `Map: <destination>`. Its notes have the skill's sections (Destination, Notes, Not yet specified, Decisions so far last, because tickets append to it). Acceptance criteria is "Destination reached, no open tickets". It moves to Done when that holds.
- **Ticket**: a subtask of the map (`parent`) in Backlog. Its notes start with `Wayfinder: <research|prototype|grilling|task>` and have `## Question` in place of Context and Acceptance criteria.
- **Blocking**: `link_task` with `blocks`, set at creation.
- **Frontier**: the map's open subtasks in NEXT or Backlog that no unfinished item blocks; NEXT first, then lowest number.
- **Claim**: `claim_task` before any work. If the claim is refused, take the next ticket of the frontier.
- **Resolve**: append `## Answer` to the ticket, move it to Done, and add a one-line gist with its id to the map with `append_notes`. Never rewrite the map's notes for this: a parallel session's line would be lost.
- **Out of scope**: append `## Out of scope` with the reason, move the ticket to Done, and add an `Out of scope:` line to the map with `append_notes`.
- **Research findings**: in the ticket's `## Answer`, or, when long, a `type: research` note in rv2-docs `20-product/` linked from it. This replaces the skill's `research/<name>` branch and the research skill's in-repo file; put that target in the research subagent's prompt.
- **Prototypes**: a logic prototype's HTML goes in rv2-docs `20-product/_attachments/`, named after the ticket and linked from `## Answer`; a UI prototype on a throwaway `prototype/<name>` branch here, never merged, linked from `## Answer`. Nothing is folded into game code under a ticket.
- **Glossary and ADRs**: domain-modeling edits follow [domain.md](domain.md) and reach this repo only through a normal scoped PR; record them as an item in Backlog.

## PRs as a request surface

Off.
