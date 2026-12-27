#!/bin/sh
# Builds AppRecipes.SoundAxes.asi and its test. The 32-bit clang of llvm-mingw must be in PATH.
set -e
cd "$(dirname "$0")"
i686-w64-mingw32-clang -O2 -Wall -Wextra -Werror -shared -static -s -o AppRecipes.SoundAxes.asi sound_axes.c
i686-w64-mingw32-clang -O1 -Wall -Wextra -static -o test_sound_axes.exe test_sound_axes.c
