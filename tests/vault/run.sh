#!/bin/bash
# Host tests of the encrypted document store. Fetches the pinned Mbed TLS when missing.
set -euo pipefail
cd "$(dirname "$0")/../.."
bash .github/scripts/fetch-mbedtls.sh >/dev/null
M=app/3rdparty/mbedtls
B=build/vault-tests
mkdir -p "$B"
for c in "$M"/library/*.c; do
    o="$B/$(basename "$c" .c).o"
    [ -f "$o" ] || echo "$c $o"
done | xargs -r -P "$(nproc)" -L 1 sh -c 'cc -std=c99 -O1 -I'"$M"'/include -I'"$M"'/library -c "$0" -o "$1"'
c++ -std=c++11 -O1 -Wall -Wextra -Werror -Iapp/src -Icore/include -Ithird_party/doctest -I$M/include \
    tests/vault/*.cpp app/src/DocumentStore.cpp app/src/DocumentBackup.cpp app/src/PinVault.cpp core/src/Document.cpp \
    "$B"/*.o -o "$B/vault_tests"
"$B/vault_tests"
