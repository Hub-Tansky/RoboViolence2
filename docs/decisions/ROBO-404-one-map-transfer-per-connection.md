# ROBO-404: one map transfer per connection

Status: Accepted (2026-12-28)

## Context

Every map request added a download, without a limit. Downloads share `sv_maxUploadRate` in list order.

## Decision

A new map request ends the connection's running download and goes to the back of the list. A connection that closes keeps none.

## Rejected

- Ignore a request while a download runs: a client that needs another map after a map change would wait for the old one.
- Keep the place in the list: repeated requests would hold the front.
