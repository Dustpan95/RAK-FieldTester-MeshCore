#!/bin/bash
set -euo pipefail
source "$(dirname "$0")/env.sh"
mkdir -p .build/flash-mocks
python3 scripts/prepare_bsp.py
python3 tests/build_stamp.py
touch .build/flash-mocks/{pin_define,uhal_flash}.h
flash="$ARDUINO_DIRECTORIES_DATA/packages/rak_rui/hardware/nrf52/4.1.0/cores/nRF5/component/udrv/flash"
gcc -std=c11 -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie -I.build/flash-mocks -I"$flash" tests/rui_flash.c -o .build/rui-flash
.build/rui-flash
gcc -std=c11 -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie -Ifirmware tests/phone.c -o .build/phone
.build/phone
g++ -std=c++14 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie -Ifirmware tests/core.cpp -o .build/test
.build/test
g++ -std=c++14 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie -Ifirmware tests/navigation.cpp -o .build/navigation
.build/navigation
g++ -std=c++14 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie -Ifirmware tests/startup.cpp -o .build/startup-test
.build/startup-test
g++ -std=c++14 -Wall -Wextra -Werror -Ifirmware tests/survey.cpp -o .build/survey-test
node tests/chirpstack.js
C="$TOOLS/crypto/libraries/Crypto"
M="$TOOLS/mesh/src"
g++ -std=c++14 -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie -Ifirmware -I"$C" tests/uplink.cpp "$C"/{AES128,AESCommon,BlockCipher,Crypto,OMAC,GF128}.cpp -o .build/uplink
python3 tests/uplink.py | .build/uplink
g++ -std=c++14 -I"$C" -I"$M" tests/mesh.cpp "$M/Packet.cpp" "$C"/{SHA256,Hash,Crypto}.cpp -o .build/mesh-test
.build/mesh-test
scripts/chat-test.sh
scripts/sim.sh
python3 tests/browser.py
python3 tests/desk.py
python3 tests/preflight.py
