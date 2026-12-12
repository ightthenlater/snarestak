# Factory one-shots

Put WAV or AIFF one-shots here with these names. On the next build they're compiled into
shellShoK and loaded by the drum presets: the close sound on layer A, the room sound on layer B.

| Drum | Close | Room |
|---|---|---|
| Kick | `kick.wav` | `kick_room.wav` |
| Snare | `snare.wav` | `snare_room.wav` |
| Rack tom | `racktom.wav` | `racktom_room.wav` |
| Floor tom | `floortom.wav` | `floortom_room.wav` |

Names are matched loosely (case, spaces, `-`/`_` don't matter, `kick_close.wav` works too).
Any missing file falls back to a built-in synthesized sound.

Tips: trim to the hit (the plugin also trims leading silence), any sample rate is fine, keep
them reasonably short (under ~3 s) since they're built into the plugin.
