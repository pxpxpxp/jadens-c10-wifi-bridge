import struct, pathlib, subprocess
d=pathlib.Path('out'); d.mkdir(exist_ok=True)
def urf(w=1200,h=1800,dpi=300,rgb=False):
    # 300 black source columns on the top 450 rows; rest white.
    bpp=3 if rgb else 1
    def rows(n,dark):
        run=b''.join(bytes([min(128, 300-k)-1])+bytes([0])*bpp for k in range(0,300,128)) if dark else b''
        return b''.join(bytes([min(256,n-k)-1])+run+b'\x80' for k in range(0,n,256))
    return b'UNIRAST\0'+struct.pack('>I',1)+bytes([bpp*8,1 if rgb else 0,0,4])+bytes(8)+struct.pack('>III',w,h,dpi)+bytes(8)+rows(450,True)+rows(h-450,False)
cases=[('gray',1200,1800,300,False,True),('rgb',1200,1800,300,True,True),
       ('short',1200,1800,300,False,False),('letter',2550,3300,300,False,True),
       ('a4',2480,3508,300,False,True),('landscape',3300,2550,300,False,True),
       ('oversize',5700,7200,300,False,False),('dpi',1200,1800,600,False,False)]
for name,w,h,dpi,rgb,ok in cases:
    infile=urf(w,h,dpi,rgb)
    if name=='short': infile=infile[:-3]
    inp=d/(name+'.urf'); out=d/(name+'.tspl')
    inp.write_bytes(infile)
    rc=subprocess.run(['./test-urf',str(inp),str(out)]).returncode
    blob=out.read_bytes(); assert (rc==0)==ok, (name,rc)
    if not ok:
        assert not blob,(name,len(blob)); continue
    header=b'BITMAP 0,0,102,1218,1,'
    body=blob.split(header,1)[1]
    pixels=body[:102*1218]
    assert body[102*1218:]==b'\r\nPRINT 1,1\r\n'
    assert len(pixels)==124236
    # Independent floating-point reference for physical fit and centering.
    if name in ('gray','rgb'): tw,th=812,1218
    else:
        factor=min(788/w,1194/h,203/300)
        tw,th=int(w*factor+.5),int(h*factor+.5)
    left,top=(812-tw)//2,(1218-th)//2
    black_w=sum(int((x+.5)*w/tw)<300 for x in range(tw))
    black_h=sum(int((y+.5)*h/th)<450 for y in range(th))
    expected=bytearray(b'\xff'*(102*1218))
    for y in range(top,top+black_h):
        for x in range(left,left+black_w): expected[y*102+x//8]&=255^(128>>(x%8))
    assert pixels==expected,(name,tw,th,black_w,black_h)
    print(f'{name}: {w}×{h} source at 300 dpi → centered {tw}×{th} on 812×1218 label')
print('Truncation, unreasonable raster dimensions and wrong resolution write zero bytes')

# Same pixels encoded as PWG Raster to exercise the other advertised format.
gray=(d/'gray.urf').read_bytes()
pwg_header=bytearray(1796)
for offset,v in ((276,300),(280,300),(372,1200),(376,1800),(388,8),(400,18)):
    struct.pack_into('>I',pwg_header,offset,v)
(d/'gray.pwg').write_bytes(b"RaS2"+pwg_header+gray[44:])
