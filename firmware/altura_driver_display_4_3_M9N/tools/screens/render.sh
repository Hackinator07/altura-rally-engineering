#!/bin/sh
# PNG of every 4.3" driver display screen, rendered on the host from the real sketch and the real
# lv_conf.h, so a layout can be checked without the unit. Usage: sh tools/screens/render.sh [outdir]
# (default: tools/screens/out). Needs gcc/g++, python3 with Pillow, and the Arduino libraries folder
# two levels up (for LVGL and lv_conf.h). Shares the host LVGL build with the 3.5" renderer.
set -e
cd "$(dirname "$0")/../.."
S=$(pwd)
A=$(cd .. && pwd)                    # the Arduino folder: libraries/lvgl, libraries/lv_conf.h
OUT=${1:-tools/screens/out}
B=${ALTURA_SCREENS_BUILD:-$HOME/screens-build}
H=tools/screens/host
L="$A/libraries/lvgl"
mkdir -p "$OUT" "$B/conf" "$B/obj" "$B/cobj43" "$B/ppm43"

sed 's/#define LV_USE_TFT_ESPI 1/#define LV_USE_TFT_ESPI 0/' "$A/libraries/lv_conf.h" > "$B/conf/lv_conf.h"

CF="-O1 -w -DLV_CONF_INCLUDE_SIMPLE -I$B/conf -I$H -I$L/src -I$L -I$S"

if [ ! -f "$B/liblvgl.a" ]; then
  echo "building LVGL for the host (once, a few minutes)..."
  find "$L/src" -name '*.c' | grep -vE '/(drivers|others/vg_lite|draw/(vg_lite|nxp|renesas|sdl|opengles|dave2d|nema_gfx)|libs/(ffmpeg|freetype|libpng|lodepng|tjpgd|libjpeg|gif|bmp|rlottie|thorvg|tiny_ttf|barcode|fsdrv)|osal/(cmsis|freertos|pthread|rtthread|windows|sdl2|mqx))' > "$B/lvgl_srcs.txt"
  while read -r f; do
    o="$B/obj/$(echo "$f" | md5sum | cut -c1-10)_$(basename "$f" .c).o"
    [ -f "$o" ] || gcc -c $CF "$f" -o "$o"
  done < "$B/lvgl_srcs.txt"
  ar rcs "$B/liblvgl.a" "$B"/obj/*.o
fi

echo "compiling the sketch for the host..."
for f in "$S"/*.c; do
  o="$B/cobj43/$(basename "$f" .c).o"
  [ -f "$o" ] && [ "$o" -nt "$f" ] || gcc -c $CF "$f" -o "$o"
done
g++ -std=gnu++17 -c $CF tools/screens/render.cpp -o "$B/render43.o"
g++ -std=gnu++17 -O1 -w "$B/render43.o" "$B"/cobj43/*.o "$B/liblvgl.a" -lm -o "$B/render43"

"$B/render43" "$B/ppm43"
python3 - "$B/ppm43" "$OUT" <<'PY'
import sys, os
from PIL import Image
src, dst = sys.argv[1], sys.argv[2]
for f in sorted(os.listdir(src)):
    if f.endswith(".ppm"):
        Image.open(os.path.join(src, f)).convert("RGB").save(os.path.join(dst, f[:-4] + ".png"))
        print("  " + f[:-4] + ".png")
PY
echo "screens in $OUT"
