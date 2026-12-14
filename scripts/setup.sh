#!/bin/bash
set -euo pipefail
source "$(dirname "$0")/env.sh"
mkdir -p "$TOOLS"
cd "$TOOLS"
fetch() {
  if [[ ! -f $1 ]]; then curl -fLsS --retry 3 "$2" -o "$1.part"; mv "$1.part" "$1"; fi
  echo "$3  $1" | sha256sum -c -
}
fetch cli.tgz https://github.com/arduino/arduino-cli/releases/download/v1.3.1/arduino-cli_1.3.1_Linux_64bit.tar.gz 376428d7d45be640c00812a71612e1742edc2f5f9ee3742a2d6da7870e079588
tar xzf cli.tgz arduino-cli
fetch wasi.tgz https://github.com/WebAssembly/wasi-sdk/releases/download/wasi-sdk-27/wasi-sdk-27.0-x86_64-linux.tar.gz b7d4d944c88503e4f21d84af07ac293e3440b1b6210bfd7fe78e0afd92c23bc2
mkdir -p wasi
tar xzf wasi.tgz -C wasi --strip-components=1
dep(){
  fetch "$1.tgz" "https://codeload.github.com/$2/tar.gz/$3" "$4"
  mkdir -p "$1"
  tar xzf "$1.tgz" -C "$1" --strip-components=1
}
dep mesh meshcore-dev/MeshCore 0ec908371c9e3e6c9244edff323990cfcf794a88 78921b1e18d6e7a6678760af45a8c5ec24061ac20221a282ae44aa0cb9d3267f
dep rak RAKWireless/RAK10701-Field-Tester 1a67e3a5cc1696dff895e0b0821feea41f5bf8ea f9761a4ef8a34acae2db0053cc9963642015dcc80ee4ee7b67b1002c6f8e1a8a
dep crypto rweather/arduinolibs 37a76b8f7516568e1c575b6dc9268da1ccaac6b6 66465c80c90ff6d52c6900dd16ce65bfbc72dac3421962ff8dbf8fcef6f82957
dep base64 Densaugeo/base64_arduino 574949c67f25d500c204ffc12ab80d576d5bd6f2 ef3ed6b51d33c4e52756d8df53886b37d232d4d7e160065ac3cc764bfd14d14c
arduino-cli core update-index
arduino-cli core install rak_rui:nrf52@4.1.0
arduino-cli lib install 'SparkFun u-blox GNSS Arduino Library@2.2.27'
python3 "$ROOT/scripts/prepare_bsp.py"
