#!/usr/bin/env python3
import hashlib,pathlib,struct,sys
pkg=pathlib.Path(sys.argv[1])
image=pkg/'airprint'
boot=(image/'bootloader.bin').read_bytes()
app=(image/'firmware.bin').read_bytes()
pt=(image/'partitions.bin').read_bytes()
def check_image(img):
    assert img[0]==0xe9
    assert struct.unpack_from('<H',img,12)[0]==9, 'not ESP32-S3'
    assert img[2]==2 and img[3]>>4==4, 'not DIO/16MB'
    off=24; cs=0xef
    for n in range(img[1]):
        addr,size=struct.unpack_from('<II',img,off)
        off+=8
        assert off+size<=len(img)
        for byte in img[off:off+size]: cs^=byte
        off+=size
    off=(off|15)
    assert img[off]==cs
    assert img[23]==1 and hashlib.sha256(img[:off+1]).digest()==img[off+1:off+33], 'invalid appended image hash'
check_image(boot)
check_image(app)
assert len(boot)<=0x8000 and len(pt)<=0x1000 and len(app)<=0x400000
old=(pkg/'rollback-0.1.2/partitions.bin').read_bytes()
assert pt[:32]==old[:32], 'NVS partition differs from previous bridge'
assert struct.unpack_from('<HBBII',pt,32)==(0x50aa,0,0,0x10000,0x400000)
assert pt[64:80]==b'\xeb\xeb'+b'\xff'*14 and pt[80:96]==hashlib.md5(pt[:64]).digest(), 'partition table checksum invalid'
assert b'Freenove FNK0085B / C10 AirPrint beta 0.2.2' in app
assert b'BETAsecret' not in app
print('ESP32-S3 image headers/checksum/SHA and partition layout verified; NVS retained.')
