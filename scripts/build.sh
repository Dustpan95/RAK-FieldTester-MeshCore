#!/bin/bash
set -euo pipefail
source "$(dirname "$0")/env.sh"
python3 "$ROOT/scripts/prepare_bsp.py"
# Use the same timestamp in RUI's version.c and the compiler date macros.
# A source archive without Git metadata can supply SOURCE_DATE_EPOCH.
if [[ -z ${SOURCE_DATE_EPOCH:-} ]]; then
    SOURCE_DATE_EPOCH=$(git show -s --format=%ct HEAD 2>/dev/null || stat -c %Y firmware/Field.ino)
fi
export SOURCE_DATE_EPOCH TZ=UTC
variant="$ARDUINO_DIRECTORIES_DATA/packages/rak_rui/hardware/nrf52/4.1.0/variants/WisCore_RAK4631_Board"
python3 scripts/build_stamp.py "$variant/version.c"
# The SDK embeds __FILE__ in error messages. Put the more specific tools
# directory last because GCC tests the last mapping first.
maps="-ffile-prefix-map=$ROOT=field -ffile-prefix-map=$TOOLS=deps"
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
cp "$TOOLS"/crypto/libraries/Crypto/{*.h,AES128.cpp,AESCommon.cpp,OMAC.cpp,GF128.cpp,BigNumberUtil.cpp,BlockCipher.cpp,Crypto.cpp,Curve25519.cpp,Ed25519.cpp,Hash.cpp,SHA256.cpp,SHA512.cpp} "$D/"
cp "$TOOLS"/rak/RAK*/RAK*/Src/libraries/{_Adafruit*,_gfxfont.h,_glcdfont.c} "$D/"
FQBN=rak_rui:nrf52:WisCoreRAK4631Board
for region in AS923 AU915 CN470 CN779 EU433 EU868 KR920 IN865 RU864 LA915; do
  opts="${opts:-}support$region=2,"
done
arduino-cli compile --jobs 4 --fqbn "$FQBN:${opts}supportUS915=1" --build-path "$B/obj" \
  --build-property 'recipe.hooks.sketch.prebuild.1.pattern=' \
  --build-property "compiler.cpp.extra_flags=$maps -I$ROOT/compat -I$D -DMAX_GROUP_CHANNELS=2 -DMAX_CONTACTS=12 -DED25519_NO_SEED -std=gnu++14" \
  --build-property "compiler.c.extra_flags=$maps -DFIELD_MANUAL_JOIN -DFIELD_PHONE -I$ROOT/firmware -I$D -DED25519_NO_SEED" "$S"
