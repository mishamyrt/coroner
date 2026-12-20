#!/bin/sh
set -eu
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export XDG_CONFIG_HOME="$tmp"
mkdir "$tmp/coroner"
config="$tmp/coroner/config.json"
printf '%s\n' '{"radius":0}' > "$config"
./build/coroner --check
for invalid in '{"topLeft":-1}' '[]' '{' 'null'; do
    printf '%s\n' "$invalid" > "$config"
    if ./build/coroner --check 2>"$tmp/error"; then exit 1; fi
    grep -q 'config.json' "$tmp/error"
done
if ./build/coroner --check --config "$tmp/missing" 2>/dev/null; then exit 1; fi
if ./build/coroner --invalid 2>/dev/null; then exit 1; fi
echo 'CLI tests passed'
