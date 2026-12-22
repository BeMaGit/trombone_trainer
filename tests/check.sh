#!/bin/sh
# after ./build.sh host
cd "$(dirname "$0")" && W=../build/dinghy/firmware && cc -O1 -g -fsanitize=address,undefined -fno-sanitize=shift -DDINGHY_HOST -DAPP_VER='"t"' -w -I$W/hal -I$W/src -I$W/gen -I$W/src -I$W/../tests -o ../build/check check.c && ../build/check
