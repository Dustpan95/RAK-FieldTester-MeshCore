#!/bin/bash
set -euo pipefail
source "$(dirname "$0")/env.sh"
M=$TOOLS/mesh
C=$TOOLS/crypto/libraries/Crypto
E=$M/lib/ed25519
mkdir -p .build/chat
cd .build/chat
# Exercise every command declared by the exact pinned upstream release.
awk '/^#define CMD_[A-Z0-9_]+ +[0-9]+/ {print $3 ","}' "$M/examples/companion_radio/MyMesh.cpp" >command_ids.inc
test "$(wc -l <command_ids.inc)" -eq 59
cp "$M/test/mocks/"{Arduino,Stream}.h .
sed -i "s|//size_t println|size_t println|" Stream.h
touch udrv_trng.h
gcc -O2 -c -DED25519_NO_SEED "$E"/*.c
g++ -O1 -g -fsanitize=address -no-pie -std=c++17 -include cstdio -ffunction-sections -fdata-sections -Wl,--gc-sections \
    -DMAX_GROUP_CHANNELS=2 -DMAX_CONTACTS=12 -DED25519_NO_SEED \
    -I"$ROOT/firmware" -I"$ROOT/compat" -I"$M/src" -I"$C" -I"$E" -I"$TOOLS/base64/src" -I. \
    "$ROOT/tests/chat.cpp" "$M"/src/{Dispatcher,Mesh,Packet,Identity,Utils}.cpp \
    "$M"/src/helpers/{StaticPoolPacketManager,BaseChatMesh,AdvertDataHelpers,TxtDataHelpers}.cpp \
    "$C"/{AES128,AESCommon,BigNumberUtil,BlockCipher,Crypto,Curve25519,Ed25519,Hash,SHA256,SHA512}.cpp \
    ./*.o -o exchange
./exchange
