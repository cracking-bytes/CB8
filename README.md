# CB8

A lightweight desktop pet for Linux on X11. CB8 roams above the panel, plays chase and helps you stay focused with an optional Brave extension.

![CB8 standing, in profile, from behind and on all fours](assets/byte-turnaround.png)

## Quick start

On Debian-based systems install the build dependencies, then build and launch from the repository root.

```sh
sudo apt install build-essential libx11-dev libxext-dev imagemagick xxd
git clone https://github.com/cracking-bytes/CB8.git
cd CB8
make
cp -n focus.example focus.conf
./byte
```

The native executable keeps the name `byte` for compatibility with the browser bridge. It draws an 80 × 96 mascot and runs without a browser or Python. The optional Brave integration runs separately.

## Controls

Click for a happy hop and a floating heart. Right-click for roaming, corner parking, a 15-second cursor chase, nap, focus, jetpack flight or quit. Parked CB8 breathes, blinks, waves, stretches, scratches his cheek and turns toward nearby cursor movement. Leave him parked for 32 seconds to see the gesture cycle, including a curious tilt, wink, heart, yawn, shy pose and dance. During chase he drops to all fours. Nap dims the lights and closes his eyes. Focus turns the lights purple. Reopen the menu to see the countdown or end early.

Drag CB8 to pick him up. His feet dangle and he starts flailing at 150 pixels above the work area floor. Release him to land and stay there, or catch him during descent by dragging again.

| Release height | Reaction |
| --- | --- |
| Below 85 px | Short drop and rebound, or park directly at floor level |
| 85–229 px | Jetpack brakes the fall |
| 230 px or higher | Parachute opens after a brief free fall |

Select **Jetpack flight** for a powered arc across the desktop. Choose **Roam** to resume walking after landing.

## Work and study

Right-click CB8 and open **Work & study** to pick a looping activity without starting a timer or blocking anything. **Auto rotate** switches activities every 16 seconds. Choose **Stay in corner** or **Roam** to put the props away.

- **Laptop and coding** feature alternating keystrokes, pauses to read the screen and a terminal that fills in as CB8 types.
- **Reading, notes and research** include turning a page, writing with a pencil and scanning a notebook with a magnifying glass.
- **Flashcards, calculator and checklist** show answer reveals, key presses and tasks being checked off.
- **Headphones, sketching, tea and timer** include a silent head bob, drawing a star, sipping from a steaming cup and winding a tomato timer.

**Start focus** keeps a selected activity or starts automatic rotation in place. You can change activities without restarting the countdown. If focus started the work session, stopping the timer returns CB8 to his earlier parked, roaming or sleeping state. You can still pick him up or click for a hop. He resumes work when he lands.

The native app draws the work poses at 20 fps and keeps no work sprite sheets in memory. The props, poses and animations run locally and do not inspect your work or play audio.

## Animation

The same joints drive walking, chasing, being held and landing. Stride phase follows distance traveled. The head pivots from the upper chest after pose blending. The eyes and antenna move independently. The fur texture comes from the back view of the character sheet above.

The renderer draws four samples per output pixel and uses alpha transparency on composited X11 desktops. It falls back to a shaped window on displays without a compositor. Active movement targets about 30 frames per second. Resting poses update less often. Steady walking reuses up to 32 frames for the current direction, about 1 MiB of X server pixmaps in addition to app memory.

## Focus setup

No distractions are selected initially. Edit focus.conf alongside the executable before opening the menu. Copy focus.example if needed. Set minutes from 1 to 240. For apps, run `xprop WM_CLASS`, click a window, and use the second quoted value. Separate names with spaces. Every two seconds during focus, visible matching windows are minimized. Set action=close only if you want to request normal window closure. This applies to every matching window and can lose unsaved work. Leave browsers off the app list for tab-level filtering.

## Brave

1. Run `python3 install-bridge.py` once for native Brave on Linux, and again if you move the project.
2. Open `brave://extensions`, enable Developer mode and choose Load unpacked. Select the extension directory here.
3. Open CB8 Focus and enter domains such as example.com. Check that it shows Ready. Test with a disposable tab. Start focus from CB8's right-click menu.

Existing and new matching HTTP(S) tabs including subdomains close during focus. Pinned and private tabs are skipped. Saving the list during focus applies it immediately. Up to 50 full URLs, potentially including private query parameters, are kept locally in the extension until cleared or displaced. Unsaved form data cannot be restored. Stop focus before reopening links. Allow about one second for the native host to synchronize. The browser extension and native bridge add memory beyond the desktop process.

To remove, quit CB8, remove CB8 Focus in Brave and delete the local.byte.focus.json file in ~/.config/BraveSoftware/Brave-Browser/NativeMessagingHosts. No login autostart is installed.

## Tests

Run `make test` with Node, Python 3, Xvfb, xwininfo and libXtst. The C tests check planted feet, turns, blinking, sleep transitions and drop thresholds without a display. Browser API tests use mocks. Desktop tests use an isolated X server and runtime directory.

## Privacy

The native host sends the remaining focus time to the extension. Tab matching and link history stay in the browser profile. No API key is needed. The manifest contains a public key to keep the extension ID stable. Keep personal settings in the ignored `focus.conf`.

## Export the mascot

Run `make export` with the usual build tools plus Python 3 and Pillow with animated WebP support. This runs without an X server. Open `dist/CB8/index.html` for the offline gallery. The exports stay local in the ignored `dist/` folder.

- `CB8-work.zip` includes just the 12 work and study loops, their frames, poses and offline viewer. In the full library, open `dist/CB8/work.html` for the same selection.
- `CB8-complete.zip` includes the gallery, artwork, animation files, individual transparent frames and source.
- `CB8-animations.zip` includes the gallery, PNG and JPG poses, GIF, APNG, WebP, sprite sheets and JSON offsets.
- `CB8-stills.zip`, `CB8-GIF.zip` and `CB8-WebP.zip` provide separate artwork and animation downloads.
- `CB8-source.zip` contains the project files needed to rebuild the app and regenerate the library.

The offline gallery supports single-frame stepping, scrubbing, speed controls and three backgrounds. Toggle Travel to compare the path with a stationary pose. Space pauses playback and the arrow keys step through frames. The 2× sheets, WebP and APNG clips use a higher-resolution fur texture during export only.

The sampler records representative input sequences for the live renderer. Each frame uses a fixed 80 × 140 canvas with room for the parachute. See the bundled format guide for placement and timing.
