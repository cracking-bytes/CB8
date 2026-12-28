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

The native executable keeps the name `byte` for compatibility with the browser bridge. It embeds the 80 × 96 sprite and runs without a browser or Python. The initial KDE X11 build used about 3.1 MiB of resident memory in one local measurement, excluding the optional browser and bridge.

## Controls

Click for a happy hop. Right-click for roaming, corner parking, a 15-second cursor chase, nap, focus, jetpack flight or quit. Parked CB8 breathes, blinks, waves and turns toward nearby cursor movement. During chase he drops to all fours. Nap dims the lights and closes his eyes. Focus turns the lights purple. Reopen the menu to see the countdown or end early.

Drag CB8 to pick him up. His feet dangle and he starts flailing at 150 pixels above the work area floor. Release him to land and stay there, or catch him during descent by dragging again.

| Release height | Reaction |
| --- | --- |
| Below 85 px | Short drop and rebound, or park directly at floor level |
| 85–229 px | Jetpack brakes the fall |
| 230 px or higher | Parachute opens after a brief free fall |

Select **Jetpack flight** for a powered arc across the desktop. Choose **Roam** to resume walking after landing.

## Focus setup

No distractions are selected initially. Edit focus.conf alongside the executable before opening the menu. Copy focus.example if needed. Set minutes from 1 to 240. For apps, run `xprop WM_CLASS`, click a window, and use the second quoted value. Separate names with spaces. Every two seconds during focus, visible matching windows are minimized. Set action=close only if you want to request normal window closure. This applies to every matching window and can lose unsaved work. Leave browsers off the app list for tab-level filtering.

## Brave

1. Run `python3 install-bridge.py` once for native Brave on Linux, and again if you move the project.
2. Open `brave://extensions`, enable Developer mode and choose Load unpacked. Select the extension directory here.
3. Open CB8 Focus and enter domains such as example.com. Check that it shows Ready. Test with a disposable tab. Start focus from CB8's right-click menu.

Existing and new matching HTTP(S) tabs including subdomains close during focus. Pinned and private tabs are skipped. Saving the list during focus applies it immediately. Up to 50 full URLs, potentially including private query parameters, are kept locally in the extension until cleared or displaced. Unsaved form data cannot be restored. Stop focus before reopening links. Allow about one second for the native host to synchronize. The browser extension and native bridge add memory beyond the desktop process.

To remove, quit CB8, remove CB8 Focus in Brave and delete the local.byte.focus.json file in ~/.config/BraveSoftware/Brave-Browser/NativeMessagingHosts. No login autostart is installed.

## Tests

Run `make test` with Node, Python 3, Xvfb, xwininfo and libXtst. Browser API tests use mocks. Desktop tests use an isolated X server and runtime directory.

## Privacy

The native host sends the remaining focus time to the extension. Tab matching and link history stay in the browser profile. No API key is needed. The manifest contains a public key to keep the extension ID stable. Keep personal settings in the ignored `focus.conf`.
