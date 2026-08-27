# LinkContext

Reports Link session state as JSON lines, one object per change:

```json
{"type":"transport","playing":true,"tempo":120.00,"peers":1,"beat":8.00,"phase":0.00}
```

It exists for desktop tooling that maps control surfaces to applications. Window
focus tells you *which* application is in front; it does not tell you whether the
set is running or at what tempo. Link already knows that for every application in
the session, so a mapping bridge can take "playing" or "stopped" as a matching
condition instead of guessing.

## Running

```sh
bin/LinkContext                      # a line whenever something changes
bin/LinkContext --every-tick         # a line every interval, for plotting
bin/LinkContext --interval-ms 250    # how often to look (default 100)
bin/LinkContext --quantum 4          # bar length for beat and phase (default 4)
bin/LinkContext --tempo-epsilon 0.5  # ignore tempo changes smaller than this
```

Tempo drifts by small amounts as peers negotiate, so by default a change under
0.01 BPM does not produce a line. Raise `--tempo-epsilon` if you only care about
deliberate tempo moves.

`SIGINT` and `SIGTERM` stop it cleanly, so it is safe to run as a child process
and kill.

## It is a passive peer

LinkContext never commits a session state. It cannot change the tempo, start or
stop anything, or otherwise disturb the session it is reporting on — which is
what makes it safe to leave running alongside a live set.

Start/stop sync is enabled, because `isPlaying()` does not follow the rest of the
session without it.
