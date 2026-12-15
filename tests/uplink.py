"""Generate synthetic 1.0.x uplinks independently using cryptography."""
import sys
from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
from cryptography.hazmat.primitives.cmac import CMAC

network = algorithms.AES(bytes(range(16)))
application = algorithms.AES(bytes(range(16, 32)))
addr = bytes.fromhex("12345678")
count = bytes.fromhex("12340100")
for size in range(1, 241):
    header = b"\x80" + addr + b"\x82" + count[:2] + b"\x01\x02\x0a"
    common = bytes(5) + addr + count + bytes(1)
    blocks = b"".join(b"\x01" + common + bytes([i+1]) for i in range((size+15)//16))
    pad = Cipher(application, modes.ECB()).encryptor().update(blocks)
    msg = header + bytes(x ^ y for x, y in zip(range(size), pad))
    mac = CMAC(network)
    mac.update(b"\x49" + common + bytes([len(msg)]) + msg)
    sys.stdout.buffer.write(bytes([len(msg)+4]) + msg + mac.finalize()[:4])
