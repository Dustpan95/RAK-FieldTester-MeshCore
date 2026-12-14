#!/bin/bash
set -euo pipefail
source "$(dirname "$0")/env.sh"
mkdir -p .build
g++ -std=c++14 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie -Ifirmware tests/core.cpp -o .build/test
.build/test
C="$TOOLS/crypto/libraries/Crypto"
M="$TOOLS/mesh/src"
g++ -std=c++14 -I"$C" -I"$M" tests/mesh.cpp "$M/Packet.cpp" "$C"/{SHA256,Hash,Crypto}.cpp -o .build/mesh-test
.build/mesh-test
scripts/chat-test.sh
scripts/sim.sh
python3 tests/browser.py
python3 tests/preflight.py
