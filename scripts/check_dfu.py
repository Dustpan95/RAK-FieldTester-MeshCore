"""Verify the Nordic application-only DFU format emitted by RUI3 4.1.0."""
import hashlib, json, re, struct, sys, zipfile
from pathlib import Path
from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.asymmetric import ec, utils

def require(ok, reason):
    if not ok:
        raise ValueError(reason)

def number(data):
    return int.from_bytes(data,'little')

def verify(path, bsp):
    key = bytes(int(h,16) for h in re.findall(r'0x([0-9a-fA-F]{2})',(bsp/'security/dfu_public_key.c').read_text()))
    require(len(key)==64,'unexpected RUI public key')
    pub=ec.EllipticCurvePublicNumbers(number(key[:32]),number(key[32:]),ec.SECP256R1()).public_key()
    with zipfile.ZipFile(path) as z:
        manifest=json.loads(z.read('manifest.json'))['manifest']
        require(list(manifest)==['application'],'must leave bootloader and SoftDevice intact')
        app=manifest['application']
        image=z.read(app['bin_file'])
        dat=z.read(app['dat_file'])
    require(dat.startswith(bytes.fromhex('128a010a4408011240080110341a02800220002800300038')) and
            dat[27:33]==bytes.fromhex('422408031220') and dat[65:77]==bytes.fromhex('480052040801120010001a40')
            and len(dat)==141,'expected Nordic signed app v1, HW52, SD 0x100, SHA256')
    size=sum((b&127)<<(7*i) for i,b in enumerate(dat[24:27]))
    require(size==len(image) and size<=0x88000,'size outside app slot')
    require(hashlib.sha256(image).digest()[::-1]==dat[33:65],'DFU hash mismatch')
    sp,pc=struct.unpack_from('<II',image)
    require(sp==0x20040000 and pc&1 and 0x27000<=pc<0x27000+size,'unexpected vectors')
    sig=utils.encode_dss_signature(number(dat[77:109]),number(dat[109:]))
    pub.verify(sig,dat[9:73],ec.ECDSA(hashes.SHA256()))
    print(f'{path.name} verified against RUI BSP key, {size} bytes, SP {sp:#x}, reset {pc:#x}')
if __name__=='__main__':
    for arg in sys.argv[2:]:
        verify(Path(arg),Path(sys.argv[1]))
