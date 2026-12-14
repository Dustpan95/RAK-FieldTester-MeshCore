"""Correct an uninitialized channel mask loop in the isolated RAK 4.1.0 installation."""
from pathlib import Path
import os
f=Path(os.environ["ARDUINO_DIRECTORIES_DATA"])/"packages/rak_rui/hardware/nrf52/4.1.0/cores/nRF5/component/service/lora/service_lora.c"
before=b'for(uint8_t i; i < 8;i++ )'
after=b'for(uint8_t i=0; i < 8;i++ ) /* Field: include selected 500 kHz channels */'
data=f.read_bytes()
if data.count(before)==1:
    f.write_bytes(data.replace(before,after))
elif data.count(after)!=1:
    raise ValueError("Unexpected RUI3 mask implementation")
