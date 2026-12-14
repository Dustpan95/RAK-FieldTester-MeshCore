"""Exercise timestamp handling without editing the installed SDK."""
from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
import runpy
import tempfile

stamp = runpy.run_path("scripts/build_stamp.py")["stamp"]
with tempfile.TemporaryDirectory() as test_dir, redirect_stdout(StringIO()):
    version = Path(test_dir) / "version.c"
    original = b'#define BUILD_DATE "20231121"\r\n#define BUILD_TIME "051539"\r\nconst int marker = 9;'
    version.write_bytes(original)
    for _ in range(2):
        stamp(version, "1709211723")
        assert version.read_bytes() == original.replace(b'20231121', b'20240229').replace(b'051539', b'130203')
    for bad in (original + b'\r\n' + original, original.replace(b"BUILD_TIME", b"OTHER")):
        version.write_bytes(bad)
        try:
            stamp(version, "0")
        except ValueError:
            assert version.read_bytes() == bad
        else:
            raise AssertionError("unexpected RUI format accepted")
print("UTC source time, repeated stamps, line endings and SDK format checks passed")
