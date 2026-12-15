"""Bundle only the verified application and signed init packet for local installation."""
import base64
import hashlib
import json
import os
import subprocess
import zipfile
from pathlib import Path

from check_dfu import verify

build = Path(".build")
path = build/"obj/Field.ino.zip"
bsp = Path(os.environ["ARDUINO_DIRECTORIES_DATA"])/"packages/rak_rui/hardware/nrf52/4.1.0"
image = verify(path, bsp)
if image != (build/"link-check.bin").read_bytes():
    raise ValueError("application differs from ELF")
with zipfile.ZipFile(path) as package:
    init = package.read(json.loads(package.read("manifest.json"))["manifest"]["application"]["dat_file"])
rev = subprocess.run(["git", "rev-parse", "--short=7", "HEAD"], capture_output=True, text=True)
html = Path("updater/index.html").read_text()
for key, value in {
    "SERIAL": Path("updater/serial.js").read_text(),
    "REV": rev.stdout.strip() or "local",
    "APPHASH": hashlib.sha256(image).hexdigest(),
    "INITHASH": hashlib.sha256(init).hexdigest(),
    "SIZE": f"{len(image):,}",
    "APP": base64.b64encode(image).decode(),
    "INIT": base64.b64encode(init).decode(),
}.items():
    html = html.replace("@@" + key + "@@", value)
if "@@" in html:
    raise ValueError("missing template value")
(build/"Install-Field.html").write_text(html)
