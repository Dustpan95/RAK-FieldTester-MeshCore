"""Verify the Nordic application-only DFU format emitted by RUI3 4.1.0."""
import hashlib, json, os, re, struct, sys, zipfile
from pathlib import Path
from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.asymmetric import ec, utils

def require(ok, reason):
    if not ok:
        raise ValueError(reason)

def number(data):
    return int.from_bytes(data,'little')

def check_bootloader(bsp):
    """Inspect only the matching BSP reference, never the connected hardware."""
    memory = {}
    base = 0
    path = bsp / "prebuilt/bootloader_nrf52840_rak4630.hex"
    for line in path.read_text().splitlines():
        record = bytes.fromhex(line[1:])
        require(line.startswith(":") and sum(record) % 256 == 0 and
                len(record) == record[0] + 5, "bad Intel HEX record")
        kind = record[3]
        if kind in (2, 4):
            base = int.from_bytes(record[4:6], "big") << (4 if kind == 2 else 16)
        elif kind == 0:
            address = base + int.from_bytes(record[1:3], "big")
            memory.update(enumerate(record[4:-1], address))
    def read(address, size):
        return bytes(memory.get(i, 255) for i in range(address, address + size))
    start = number(read(0x10001014, 4))
    version = read(0xFD800, 32).split(b"\0")[0]
    require(start == 0xF4000 and version == b"RUI_BOOT_0.7_nRF52840", "unexpected reference bootloader")
    print(f"BSP reference only: {version.decode()} at {start:#x}")

def verify(path, bsp):
    key = bytes(int(h,16) for h in re.findall(r'0x([0-9a-fA-F]{2})',(bsp/'security/dfu_public_key.c').read_text()))
    require(len(key)==64,'unexpected RUI public key')
    pub=ec.EllipticCurvePublicNumbers(number(key[:32]),number(key[32:]),ec.SECP256R1()).public_key()
    with zipfile.ZipFile(path) as z:
        manifest=json.loads(z.read('manifest.json'))['manifest']
        require(list(manifest)==['application'],'must leave bootloader and SoftDevice intact')
        app=manifest['application']
        expected = {"manifest.json", app["bin_file"], app["dat_file"]}
        require(len(z.namelist()) == 3 and set(z.namelist()) == expected, "unexpected ZIP contents")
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
    return image

if __name__ == "__main__":
    _, bsp_dir, factory_zip, candidate_zip, binary = sys.argv
    bsp = Path(bsp_dir)
    check_bootloader(bsp)
    factory = verify(Path(factory_zip), bsp)
    project = verify(Path(candidate_zip), bsp)
    require(b"RAK10701-PLUS" in factory and b"V1.0.1" in factory, "wrong factory model or version")
    for data in [factory, project]:
        for marker in [b"RUI_4.1.0_RAK4631", b"AT+BOOTVER\0", b"AT+BOOT\0",
                       b"WisCore_RAK4631_Board/rui_inner_main.c"]:
            require(marker in data.replace(b"\\", b"/"), f"missing expected build marker {marker!r}")
    require(project == Path(binary).read_bytes(), "DFU application differs from linked ELF")
    for path in (Path.cwd(), Path(os.environ["TOOLS"])):
        require(os.fsencode(path) + b"/" not in project, "local build path in application")
    require(b"deps/data/packages/rak_rui/" in project, "SDK path mapping missing")
    print("Factory and candidate board, RUI and USB command markers match. ELF bytes verified.")
