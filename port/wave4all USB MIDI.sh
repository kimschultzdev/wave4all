#!/bin/bash
# PORTMASTER: wave4all.zip, wave4all USB MIDI.sh
# wave4all as a USB MIDI device: connect the R36's OTG port to a computer, run this, and the computer
# (Ableton, any DAW) sees a MIDI port called "wave4all". Notes from the DAW play wave4all; the sticks
# send CC 16-19 back. The sound still comes out of the R36 (headphone out -> your interface).
# Until the R36 restarts, the OTG port is a USB device (a USB keyboard in that port won't work).
# What it found is written to ports/wave4all/usb-midi.txt -- send that file if it doesn't work.
# Kim Schultz · @kimschultz.jpg · kimschultz.com.br -- GPL-3.0-or-later
XDG_DATA_HOME=${XDG_DATA_HOME:-$HOME/.local/share}
if [ -d "/opt/system/Tools/PortMaster/" ]; then controlfolder="/opt/system/Tools/PortMaster"
elif [ -d "/opt/tools/PortMaster/" ]; then controlfolder="/opt/tools/PortMaster"
elif [ -d "$XDG_DATA_HOME/PortMaster/" ]; then controlfolder="$XDG_DATA_HOME/PortMaster"
else controlfolder="/roms/ports/PortMaster"; fi
source "$controlfolder/control.txt"

GAMEDIR="/$directory/ports/wave4all"
REPORT="$GAMEDIR/usb-midi.txt"
G=/sys/kernel/config/usb_gadget/wave4all

{
  echo "== wave4all USB MIDI == $(date)"
  echo "kernel: $(uname -r)  CFW=${CFW_NAME} ${CFW_VERSION}"
  echo "-- USB device controllers (/sys/class/udc):"; ls /sys/class/udc 2>&1
  echo "-- OTG role:"; cat /sys/class/usb_role/*/role 2>&1; cat /sys/kernel/debug/usb/*/mode 2>/dev/null
  $ESUDO modprobe libcomposite 2>&1; $ESUDO modprobe usb_f_midi 2>&1
  mountpoint -q /sys/kernel/config || $ESUDO mount -t configfs none /sys/kernel/config 2>&1
  echo "-- gadgets already there:"; ls /sys/kernel/config/usb_gadget 2>&1
  UDC=$(ls /sys/class/udc 2>/dev/null | head -1)
  if [ -z "$UDC" ]; then
    echo "RESULT: no USB device controller -- this firmware keeps the OTG port in host mode."
  elif [ ! -d /sys/kernel/config/usb_gadget ]; then
    echo "RESULT: no configfs USB gadget support in this kernel."
  else
    # another gadget (e.g. the firmware's own USB network / MTP) may hold the port: unbind it first
    for o in /sys/kernel/config/usb_gadget/*; do
      [ "$o" = "$G" ] && continue
      [ -n "$(cat "$o/UDC" 2>/dev/null)" ] && { echo "unbinding $o"; echo "" | $ESUDO tee "$o/UDC" > /dev/null; }
    done
    if [ ! -d "$G" ]; then
      $ESUDO mkdir -p "$G/strings/0x409" "$G/configs/c.1/strings/0x409"
      echo 0x1d6b | $ESUDO tee "$G/idVendor" > /dev/null          # Linux Foundation
      echo 0x0104 | $ESUDO tee "$G/idProduct" > /dev/null         # multifunction composite gadget
      echo "Kim Schultz" | $ESUDO tee "$G/strings/0x409/manufacturer" > /dev/null
      echo "wave4all" | $ESUDO tee "$G/strings/0x409/product" > /dev/null
      echo "wave4all" | $ESUDO tee "$G/configs/c.1/strings/0x409/configuration" > /dev/null
      echo 250 | $ESUDO tee "$G/configs/c.1/MaxPower" > /dev/null
      if $ESUDO mkdir "$G/functions/midi.usb0" 2>&1; then
        echo "wave4all" | $ESUDO tee "$G/functions/midi.usb0/id" > /dev/null
        echo 1 | $ESUDO tee "$G/functions/midi.usb0/in_ports" > /dev/null
        echo 1 | $ESUDO tee "$G/functions/midi.usb0/out_ports" > /dev/null
        $ESUDO ln -s "$G/functions/midi.usb0" "$G/configs/c.1/"
      else
        echo "RESULT: the kernel has no USB MIDI function (usb_f_midi)."
      fi
    fi
    if [ -d "$G/functions/midi.usb0" ]; then
      echo "$UDC" | $ESUDO tee "$G/UDC" > /dev/null 2>&1
      sleep 1
      echo "-- bound to: $(cat $G/UDC 2>&1)"
      echo "-- MIDI ports now:"; ls /dev/snd 2>&1
      [ -n "$(cat $G/UDC 2>/dev/null)" ] && echo "RESULT: OK -- look for a MIDI port named 'wave4all' on the computer."
    fi
  fi
} > "$REPORT" 2>&1
sync

# then wave4all itself, as usual
exec "/$directory/ports/wave4all.sh"
