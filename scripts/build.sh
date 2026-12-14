#!/bin/bash
set -euo pipefail
source "$(dirname "$0")/env.sh"
python3 "$ROOT/scripts/prepare_bsp.py"
B="$ROOT/.build"
S="$B/Field"
D="$S/src"
mkdir -p "$D/helpers" "$B/obj"
cp firmware/* "$S"
cp "$TOOLS"/mesh/src/*.{h,cpp} "$D/"
cp "$TOOLS"/mesh/src/helpers/*.h "$D/helpers/"
cp "$TOOLS"/mesh/src/helpers/{StaticPoolPacketManager,AdvertDataHelpers,TxtDataHelpers,BaseChatMesh}.cpp "$D/helpers/"
cp "$TOOLS"/mesh/lib/ed25519/*.{h,c} "$D/"
cp "$TOOLS"/base64/src/* "$D/"
cp -r "$TOOLS"/crypto/libraries/Crypto/utility "$D/"
cp "$TOOLS"/crypto/libraries/Crypto/{*.h,AES128.cpp,AESCommon.cpp,BigNumberUtil.cpp,BlockCipher.cpp,Crypto.cpp,Curve25519.cpp,Ed25519.cpp,Hash.cpp,SHA256.cpp,SHA512.cpp} "$D/"
cp "$TOOLS"/rak/RAK*/RAK*/Src/libraries/{_Adafruit*,_gfxfont.h,_glcdfont.c} "$D/"
FQBN=rak_rui:nrf52:WisCoreRAK4631Board
for region in AS923 AU915 CN470 CN779 EU433 EU868 KR920 IN865 RU864 LA915; do
  opts="${opts:-}support$region=2,"
done
arduino-cli compile --jobs 4 --fqbn "$FQBN:${opts}supportUS915=1" --build-path "$B/obj" \
  --build-property "compiler.cpp.extra_flags=-I$ROOT/compat -I$D -DMAX_GROUP_CHANNELS=2 -DMAX_CONTACTS=12 -DED25519_NO_SEED -std=gnu++14" \
  --build-property "compiler.c.extra_flags=-DFIELD_MANUAL_JOIN -I$D -DED25519_NO_SEED" "$S"
