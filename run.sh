#!/bin/bash
set -eu
umask 077
root=$(cd "$(dirname "$0")" && pwd)
bin=$(realpath "${DOLPHIN_BIN:?}")
game=$(realpath "${GAME:?}")
test "$(id -u)" != 0
test "$(uname -m)" = aarch64
test -f "$root/flipper.so"
test "$(sha256sum < "$game" | cut -d' ' -f1)" = 4d50a7150d78a3b3cce7405ce189eec60b68378857e6b08ff13ad58d05c3a7f9
test "$(sha256sum < "$bin" | cut -d' ' -f1)" = 367b57e6f28dcb47758a8c6f04c74605bd88cbcafd448decd43bbe4671a2797c
glxinfo -B | grep 'OpenGL renderer.*Mali-G31.*Panfrost'
xrandr | grep -E '^HDMI-[0-9]+ connected (primary )?640x480\+0\+0'
xrandr | grep -E '^ +640x480 +60\.00\*'
dev=${BT_DEVICE:?}
[[ $dev =~ ^([[:xdigit:]]{2}:){5}[[:xdigit:]]{2}$ ]]
bluealsa-cli list-pcms | grep -i "dev_${dev//:/_}/a2dpsrc" >/dev/null
work=$(mktemp -d "$PWD/walk.XXXXXXXX")
echo "$work"
cd "$work"
mkdir -p user/Logs user/Config
export DOLPHIN_EMU_USERPATH="$PWD/user"
printf '[DSP]\nDSPThread = True\n' > user/Config/Dolphin.ini
export ALSA_CONFIG_PATH="$PWD/audio.conf"
printf '%s\n' '</usr/share/alsa/alsa.conf>' "pcm.!default { type plug slave.pcm \"bluealsa:DEV=$dev,PROFILE=a2dp\" }" > "$ALSA_CONFIG_PATH"
n=route
set -- -C Graphics.Settings.CPUCull=False -C Graphics.Settings.ShowFPS=False -C Graphics.Settings.ShowVPS=False -C Graphics.Settings.ShowSpeed=False \
 -C Dolphin.Core.GPUDeterminismMode=fake-completion -C Graphics.Settings.SafeTextureCacheColorSamples=8 \
 -C Graphics.Settings.ShaderCache=False -C Dolphin.Core.JITFollowBranch=True -C Dolphin.DSP.Backend=ALSA -C Dolphin.DSP.Volume=90 -C Graphics.Hacks.ImmediateXFBEnable=True
LD_PRELOAD="$root/flipper.so" "$bin" -p x11 -v OGL -u "$PWD/user" -C Graphics.Settings.InternalResolution=1 -C Graphics.Settings.ShowFPS=True -C Graphics.Settings.ShowVPS=True -C Graphics.Settings.LogRenderTimeToFile=True -C Dolphin.Display.RenderWindowWidth=640 -C Dolphin.Display.RenderWindowHeight=480 -C Graphics.Settings.ShowSpeed=True "$@" -e "$game" > "$n.log" 2>&1 &
p=$!
echo "$p" > "$n.pid"
trap 'if kill -0 "$p" 2>/dev/null; then kill -INT "$p"; fi' EXIT
sleep 8
w=$(xdotool search --name 'Dolphin' | head -1)
xdotool windowfocus "$w"
press(){ xdotool keydown "$1"; sleep .4; xdotool keyup "$1"; }
press Right; sleep .5; press x; sleep 2; press x; sleep 3
xwd -root -silent -out "$n-title.xwd"
press Return; sleep 2
python3 "$root/forest.py" "$n" "$p"
kill -0 "$p"
cp user/Logs/vblank_times.txt "$n"/all-vblank.txt
kill -INT "$p"
wait "$p"
trap - EXIT




grep -aE 'four enabled [0-9]+ objects=1' route.log
grep -q 'Starting IO loop' route.log
python3 "$root/score.py" route
