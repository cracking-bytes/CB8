# CB8 implementation plan

1. Build the Linux X11 companion with the approved full-body artwork. Keep the sprite small and leave transparent pixels clickable underneath.
2. Add corner parking, drag, roaming, petting, cursor play, rest and a context menu. Sleep between events.
3. Add a timed focus session with explicit app and site lists. Minimize matching apps by default. Support graceful close on opt-in. Keep a way to stop early.
4. Connect Brave through a local native messaging host. Require explicit site selection, preserve closed links locally and exempt pinned tabs.
5. Test under an isolated display, measure idle memory and launch on KDE. Verify browser logic separately from live browser authorization.

Future work includes custom walking frames, additional personalities, rewards, room, scheduled profiles and Wayland support.
