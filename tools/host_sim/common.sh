# Shared by the host simulator scripts. Sets ROOT, OUT and ARCH (-m32 when gcc-multilib is installed, otherwise native).
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT
if echo 'int main(void){return 0;}' | gcc -m32 -x c - -o /dev/null 2>/dev/null; then ARCH=-m32; else ARCH=; fi
# $1 = program source in tools/host_sim, $2 = output binary, rest = extra gcc flags
host_build() {
    local src="$1" out="$2"; shift 2
    gcc $ARCH -O1 -std=gnu11 -w -fno-strict-aliasing -DWIA_HOST_SIM -D'PORT_WDG_FEED()=host_step()' \
        -include "$ROOT/tools/host_sim/host_hooks.h" "$@" \
        -I"$ROOT/VM/inc" -I"$ROOT/VM/port" -I"$ROOT/Platform/STM32G030F6P6" -I"$ROOT/tools/host_sim" \
        "$ROOT/tools/host_sim/$src" "$ROOT"/VM/src/*.c -o "$out"
}
