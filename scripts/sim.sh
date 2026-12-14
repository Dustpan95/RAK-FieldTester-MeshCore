#!/bin/bash
set -euo pipefail
source "$(dirname "$0")/env.sh"
mkdir -p .build
"$TOOLS/wasi/bin/clang++" -Ifirmware -std=c++14 -Oz -mexec-model=reactor -fno-exceptions -fno-rtti \
    -Wl,--allow-undefined,--export=touch,--export=frame,--export=config,--export=init,--strip-all sim/sim.cpp -o .build/app.wasm
python3 - <<'PY'
from pathlib import Path
from base64 import b64encode
Path('.build/Simulator.html').write_text(Path('sim/index.html').read_text().replace('WASM_BYTES',b64encode(Path('.build/app.wasm').read_bytes()).decode()))
PY
