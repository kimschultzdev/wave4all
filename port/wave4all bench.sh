#!/bin/bash
# PORTMASTER: wave4all-bench
# wave4all bench: a speed test for the R36. Shows on screen how much of one CPU core Vital's
# sound engine needs for 11 test sounds (~1-2 min), then plays a pad on the speaker for 8 s.
# Results: ports/wave4all-bench/bench.txt (and log.txt). Press any button at the end to exit.
# Kim Schultz · @kimschultz.jpg · kimschultz.com.br -- GPL-3.0-or-later
# (same launcher setup as daw4all2, which runs on the R36)
XDG_DATA_HOME=${XDG_DATA_HOME:-$HOME/.local/share}
if [ -d "/opt/system/Tools/PortMaster/" ]; then controlfolder="/opt/system/Tools/PortMaster"
elif [ -d "/opt/tools/PortMaster/" ]; then controlfolder="/opt/tools/PortMaster"
elif [ -d "$XDG_DATA_HOME/PortMaster/" ]; then controlfolder="$XDG_DATA_HOME/PortMaster"
else controlfolder="/roms/ports/PortMaster"; fi
source "$controlfolder/control.txt"
[ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"
get_controls

GAMEDIR="/$directory/ports/wave4all-bench"
BINARY="w4bench.${DEVICE_ARCH}"
cd "$GAMEDIR"
> "$GAMEDIR/log.txt" && exec > >(tee "$GAMEDIR/log.txt") 2>&1
echo "== wave4all bench launcher == $(date)"
echo "CFW=${CFW_NAME} ${CFW_VERSION} device=${DEVICE_NAME} panel=${DISPLAY_WIDTH}x${DISPLAY_HEIGHT}"
sync

export W4_HANDHELD=1
export W4_OUT="$GAMEDIR/bench.txt"
export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"

$ESUDO chmod +x "$GAMEDIR/$BINARY"
# gptokeyb only as the Select+Start kill switch; every key is unassigned.
$GPTOKEYB2 "$BINARY" -c "$GAMEDIR/w4bench.gptk" > /dev/null 2>&1 &
pm_platform_helper "$GAMEDIR/$BINARY"

./"$BINARY"
echo "[launcher] exit $?"
sync
pm_finish
