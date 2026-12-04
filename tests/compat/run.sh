#!/bin/sh
set -eu
b=/bin/busybox
mode=$1
size=$2
url=http://127.0.0.1:8123/index.html
if [ "${3:-}" = upstream ]; then
    [ -r /compat/www/botd.js ] || { echo "Prepare the image with --upstream"; exit 1; }
    url="$url?upstream"
fi
font=/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf
echo "VERSION $(/opt/chromium/chrome --version)"
if [ ! -e "$font" ]; then echo "FONT missing"
elif inventory=$($b sha256sum "$font"); then echo "FONT $inventory"
else echo "FONT unknown"; fi
/compat/server &
server=$!
trap 'kill "$server" 2>/dev/null || true' EXIT
set -- --disable-gpu --user-data-dir=/tmp/compat-profile --no-first-run
if [ "$size" != default ]; then set -- "$@" "--window-size=$size"; fi
if [ "$mode" = headful ]; then
    /usr/bin/Xvfb :0 -screen 0 1024x768x24 -nolisten tcp -nolisten local -noreset &
    until [ -S /tmp/.X11-unix/X0 ]; do $b sleep 0.05; done
    set -- "$@" --in-process-gpu --ozone-platform=x11 --window-position=0,0
else
    set -- "$@" --headless --in-process-gpu --disable-software-rasterizer --screenshot=/tmp/compat.png
fi
/opt/chromium/chrome "$@" "$url" &
chrome=$!
echo "BROWSER_PID $chrome"
for i in $($b seq 1 300); do
    [ ! -f /tmp/report.json ] || break
    $b sleep 0.1
done
[ -s /tmp/report.json ] || { echo "Page did not report"; exit 1; }
if [ "$mode" = headful ]; then
    /compat/display
else
    wait "$chrome"
fi
report=$($b cat /tmp/report.json)
printf 'REPORT %s\n' "$report"
echo PNG_BEGIN
$b base64 /tmp/compat.png
echo PNG_END
