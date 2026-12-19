#!/bin/sh
# The instrument's own tests, on this computer: no hardware, no simulator.
set -e
cd "$(dirname "$0")/.."
mkdir -p build/tests
CC="${CC:-cc}"
F="-O1 -g -fsanitize=address,undefined -std=c99 -Wall -Wextra -Wno-misleading-indentation"
$CC $F -o build/tests/lang tests/lang_dump.c app/core/orca.c
node tests/lang_ref.mjs tests/prototype/engine.js build/tests/lang 3000
$CC $F -o build/tests/panel tests/panel_test.c app/core/*.c -lm
build/tests/panel build/tests
$CC $F -O2 -std=gnu99 -o build/tests/new tests/new_test.c app/core/*.c -lm
build/tests/new
$CC $F -O2 -std=gnu99 -Wno-unused-const-variable -o build/tests/book tests/book_test.c app/core/*.c -lm
build/tests/book
