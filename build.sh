#!/bin/sh
# Build TROMBONE TRAINER on Dinghy 0.6.1.
#   ./build.sh host [script [fps]]    run it on this computer: screens as PNG and the sound in build/dinghy/build/host/
#   ./build.sh fw [--release X.Y]     the FM-1 package -> dist/ (JieLi's toolchain and AC79 SDK: see README)
set -e
ROOT="$(cd "$(dirname "$0")" && pwd)"
SRC="${DINGHY:-$ROOT/vendor/dinghy}"
WORK="$ROOT/build/dinghy"

if [ ! -f "$SRC/firmware/src/platform.c" ]; then
    git clone -q --branch v0.6.1 --depth 1 https://github.com/zvenson/dinghy.git "$SRC"
fi
[ -f "$ROOT/firmware/assets.h" ] || python3 "$ROOT/tools/gen_assets.py"
case "$2" in ""|--*) SCRIPT="" ;; *) SCRIPT="$(realpath "$2")" ;; esac

# a fresh copy of Dinghy with our app in it (the vendor tree stays untouched)
rm -rf "$WORK"
mkdir -p "$WORK"
(cd "$SRC" && tar --exclude=.git --exclude=build -cf - .) | (cd "$WORK" && tar -xf -)
cp "$ROOT/firmware/trombone.c" "$WORK/firmware/src/dinghy.c"
cp "$ROOT"/firmware/*.h "$WORK/firmware/src/"
python3 - "$WORK/tools/build.py" <<'PY'
import sys
p = sys.argv[1]
s = open(p).read()
for old, new in [
    ('"fm1": "FM-1_99"', '"fm1": "FM-1_7424410"'),       # identity FM-1_74244 + 1 0 N for version 1.N (the block 74244xxx is ours)
    ('DATA_FAMILY = "DINGHY"', 'DATA_FAMILY = "TROMBON"'),
    ('SCREEN_NAME = "DINGHY"', 'SCREEN_NAME = "TROMBONE"'),
    ('SCREEN_COLOUR = 0xB47F', 'SCREEN_COLOUR = 0xFE05'),  # gold
    ('PRODUCT = "FM-1_990"', 'PRODUCT = "FM-1_74244100"'),
    ('name = f"dinghy{suffix}.fwsc"', 'name = f"trombone-trainer{suffix}.fwsc"'),
    ('name = f"dinghy-{a.release}{suffix}.fwsc"', 'name = f"trombone-trainer-{a.release}{suffix}.fwsc"'),
]:
    if s.count(old) != 1:
        sys.exit(f"build.py: expected one {old!r} (another Dinghy version?)")
    s = s.replace(old, new)
open(p, "w").write(s)
PY

cd "$WORK"
case "${1:-host}" in
host) APP_VER="${APP_VER:-1.0}" tests/run_host.sh ${SCRIPT:+"$SCRIPT"} ;;
fw)
    shift
    ./build.sh "$@"
    mkdir -p "$ROOT/dist"
    cp build/trombone-trainer*.fwsc "$ROOT/dist/"
    ls -l "$ROOT"/dist/*.fwsc
    ;;
*) echo "usage: $0 host [script] | fw [--release X.Y]"; exit 2 ;;
esac
