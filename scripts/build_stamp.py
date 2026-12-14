"""Use a source timestamp in the two RUI build fields normally set to local time."""
from datetime import datetime, timezone
import os
from pathlib import Path
import re
import sys


def stamp(version, epoch):
    when = datetime.fromtimestamp(int(epoch), timezone.utc)
    original = data = version.read_bytes()
    for field, fmt in [(b"BUILD_DATE", "%Y%m%d"), (b"BUILD_TIME", "%H%M%S")]:
        line = b"#define " + field + b' "' + when.strftime(fmt).encode("ascii") + b'"'
        data, count = re.subn(rb'^#define ' + field + rb' "[^"\r\n]*"(?=\r?$)', line, data, flags=re.M)
        if count != 1:
            raise ValueError(f"Unexpected RUI3 version field {field!r}")
    if original != data:
        version.write_bytes(data)
    print("RUI3 source timestamp", when.isoformat())


if __name__ == "__main__":
    stamp(Path(sys.argv[1]), os.environ["SOURCE_DATE_EPOCH"])
