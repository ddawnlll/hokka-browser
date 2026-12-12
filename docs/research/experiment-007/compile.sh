#!/bin/bash
# Experiment 007: serial timing of one frozen Goose-generated translation unit.
# Run from the Hokka checkout after generating build/hokka_core.c; no source is modified.
set -euo pipefail

output=docs/research/experiment-007/compile-raw.log
sdk=$(xcrun --show-sdk-path)
scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT
exec > "$output" 2>&1

for repetition in {1..10}; do
    for compiler in /usr/bin/clang /opt/homebrew/bin/gcc-15; do
        for configuration in default release; do
            flags=(-isysroot "$sdk")
            if [[ $configuration == release ]]; then
                flags+=(-O2)
                if [[ $compiler == */gcc-15 ]]; then
                    flags+=(-fno-ipa-sra)
                fi
            fi
            rm -f "$scratch/core.o"
            printf '\nrun %s %s %s\n' "$repetition" "$compiler" "$configuration"
            printf ' %q' "$compiler" "${flags[@]}" -c build/hokka_core.c -o "$scratch/core.o"
            printf '\n'
            /usr/bin/time -lp "$compiler" "${flags[@]}" -c build/hokka_core.c -o "$scratch/core.o"
            stat -f 'object_bytes %z' "$scratch/core.o"
        done
    done
done
