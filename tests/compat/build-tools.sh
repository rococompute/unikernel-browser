#!/bin/sh
set -eu
apt-get update -qq
DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends busybox-static gcc libc6-dev libx11-dev libpng-dev
cp /bin/busybox /out/busybox
cc -Wall -Wextra -O2 /src/display.c -lX11 -lpng -o /out/display
cc -Wall -Wextra -O2 -fPIE -pie /src/server.c -o /out/server
