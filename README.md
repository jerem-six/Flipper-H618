# Flipper-H618

**v0.1.0 · Experimental GameCube benchmark for the Allwinner H618**

Can an H618 keep a dense forest moving at 30 rendered frames per second? On a KICKPI K2B V2, three short automated walks through [FlorentMax’s Mushroom Nightmare](https://florentmax.itch.io/mushroom-nightmare-gamecube) cleared that threshold at native 1× with 640×480 HDMI output and Bluetooth stereo. The game targets 50 Hz, so the threshold represents 60% emulation speed.

| Walk | Guest speed | Rendered FPS | Lowest 50-tick speed | Peak sensor |
| --- | ---: | ---: | ---: | ---: |
| 1 | 74.50% | 37.19 | 63.37% | 74.9 °C |
| 2 | 74.31% | 37.16 | 63.69% | 75.0 °C |
| 3 | 74.37% | 37.24 | 63.93% | 76.0 °C |

Each walk lasted about 16 seconds. Scenery and input timing vary. These are Dolphin counters. Physical HDMI flips, pixel accuracy, sustained performance and other games remain unverified. The audio path was active during the repeats. There was no listening test for these measurements.

## What changed

The G31 path copies 16-bit indices while computing draw bounds, specializes a texture and color shader, and uses normalized texture coordinates. Texture rounding can differ from Dolphin. The ARM64 path keeps distance calculations in registers across groups of four and rejects distant objects in batches. The launcher enables Immediate XFB and uses fake-completion synchronization.

The presentation setting mattered most in the final comparison. With the same revised JIT and Immediate XFB omitted, the lowest guest block reached 59.66%. The earlier JIT with Immediate XFB reached 62.73%. Both controls are single walks. The control directories contain measurements only.

## Check the evidence on any machine

Run from the repository root with Python 3. The verifier checks the source and evidence hashes and runs the original scorer against all five traces. The delayed control is expected to miss the threshold.

    python3 verify.py

The scorer splits the first 600 intervals into twelve blocks of 50 for each counter. Every block needs at least 30 events per second. The verifier also checks all 551 sliding windows per stream. The lowest rolling guest speed across the three passing walks was 61.10%. Short individual stalls still occur. Route averages include the final partial block and time spent releasing inputs.

## Run on the test hardware

**Use a dedicated X11 session and a disposable profile.** The library recognizes specific generated ARM64 blocks and rewrites them inside the running Dolphin process. A mismatch can cause incorrect emulation or a crash. Never preload it globally. The launcher checks exact game and binary hashes. Never disable those checks. No game, emulator, graphics driver or firmware is included.

Tested on Debian 13 ARM64 with Linux 6.18.64, Cortex-A53 and Mali-G31 MC1 at stock clocks. The test used Debian Dolphin 2503+dfsg-1+deb13u1 (nogui) and Mesa 26.1.6 Panfrost via GLX. Mesa 25.0.7 crashed entering gameplay on this board. Use a working Dolphin setup with the matching shared libraries and data files.

1. Install GCC, Make, glibc development files, GLX and OpenSSL headers, Python 3, Bash, glxinfo, xrandr, xdotool, xwd and BlueALSA with its ALSA plugin and CLI.
2. Set the HDMI display to 640×480 at 60.00 Hz with its origin at 0,0. Close other Dolphin windows. Connect a Bluetooth speaker via A2DP. Lower the speaker volume first. Dolphin starts at 90%.
3. Set the paths and speaker address below to your own values. Run as an ordinary user with access to the display, GPU and audio.

    ```sh
    export DOLPHIN_BIN=/path/to/dolphin-emu-nogui
    export GAME=/path/to/mushroom.dol
    export BT_DEVICE=00:11:22:33:44:55
    make check
    bash run.sh
    ```

The native tests cover one million chain cases and 200,000 object cases. They cannot establish full guest correctness. The launcher focuses a Dolphin window, sends keyboard events and captures the entire X11 root window. Leave it undisturbed. It creates a private `walk.*` directory containing screenshots, configuration, device data and timings. Keep that directory private.

Review the start and end images to check the route. Look for both JIT paths in the log (`four enabled` with `objects=1`) and an active BlueALSA stream. The timed walk stops above 83 °C. If BlueALSA omits the expected debug message, the launcher can exit before scoring. Check playback independently and run `python3 score.py walk.YOUR_RUN/route` for timing alone.

To return to the original environment, exit the test and launch Dolphin normally. The preload applies only to the test process. Restore your previous display mode and speaker volume if you changed them.
