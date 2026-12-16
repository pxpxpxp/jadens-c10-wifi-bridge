#!/usr/bin/env python3
import http.client, pathlib, socket, struct, subprocess, tempfile, time
root=pathlib.Path(__file__).resolve().parent
def attr(tag,key,val):
    if isinstance(val,str): val=val.encode()
    key=key.encode()
    return bytes([tag])+struct.pack('>H',len(key))+key+struct.pack('>H',len(val))+val

with socket.socket() as s:
    s.bind(('127.0.0.1',0))
    port=s.getsockname()[1]
uri=f'ipp://127.0.0.1:{port}/ipp/print'
def request(op,more=b'',data=b'',chunked=False):
    p=struct.pack('>BBHI',2,0,op,1)+b'\x01'+attr(0x47,'attributes-charset','utf-8')+attr(0x48,'attributes-natural-language','en')+attr(0x45,'printer-uri',uri)+more+b'\x03'+data
    conn=http.client.HTTPConnection('127.0.0.1',port,timeout=3)
    conn.request('POST','/ipp/print',iter((p[:55],p[55:])) if chunked else p,{'Content-Type':'application/ipp'},encode_chunked=chunked)
    res=conn.getresponse()
    p=res.read()
    assert res.status==200 and len(p)>=8,(res.status,p)
    conn.close()
    return struct.unpack_from('>H',p,2)[0],p

def run(dest):
    p=subprocess.Popen([root/'test-ipp',str(port),dest])
    try:
        for n in range(40):
            try: st,payload=request(0xb); break
            except ConnectionRefusedError: time.sleep(.05)
        else: raise RuntimeError('listener did not start')
        assert st==0
        for term in (b'na_index-4x6_4x6in',b'W8',b'RS300',b'image/urf',b'JADENS C10',b'printer-icons',b'/icon.png'):
            assert term in payload,term
        f=attr(0x49,'document-format','image/urf')
        gray=(root/'out/gray.urf').read_bytes()
        expect=(root/'out/gray.tspl').read_bytes()
        for name in ('short','oversize','dpi'):
            st,result=request(2,f,(root/f'out/{name}.urf').read_bytes())
            assert attr(0x23,"job-state",struct.pack(">I",8)) in result and dest.read_bytes()==b'',(name,st)
        for n in range(1,11):
            st,result=request(2,f,gray,chunked=bool(n%2))
            assert attr(0x23,"job-state",struct.pack(">I",9)) in result and st<0x400 and dest.read_bytes()==expect*n,(n,st)
        for name in ('letter','a4','landscape'):
            expected=(root/f'out/{name}.tspl').read_bytes()
            prev=dest.read_bytes()
            st,result=request(2,f,(root/f'out/{name}.urf').read_bytes())
            assert attr(0x23,'job-state',struct.pack('>I',9)) in result and st==0 and dest.read_bytes()==prev+expected
        prev=dest.read_bytes()
        st,created=request(5,f)
        key=b'\x21\x00\x06job-id\x00\x04'
        assert st==0 and key in created
        jobid=created.split(key,1)[1][:4]
        st,result=request(6,attr(0x21,'job-id',jobid)+attr(0x22,'last-document',b"\x01")+f,gray)
        assert attr(0x23,'job-state',struct.pack('>I',9)) in result and st==0 and dest.read_bytes()==prev+expect
        prev=dest.read_bytes()
        st,result=request(2,attr(0x49,'document-format','image/pwg-raster'),(root/'out/gray.pwg').read_bytes())
        assert attr(0x23,'job-state',struct.pack('>I',9)) in result and st==0 and dest.read_bytes()==prev+expect
        c=http.client.HTTPConnection("127.0.0.1",port,timeout=3)
        c.request("GET","/")
        resp=c.getresponse()
        assert resp.status==200 and resp.getheader("Content-Type")=="text/plain; charset=utf-8"
        assert resp.read()==b"IPP print service. Use your system print dialog.\n"
        c.close()
        c=http.client.HTTPConnection("127.0.0.1",port,timeout=3)
        c.request("GET","/icon.png")
        resp=c.getresponse()
        assert resp.status==200 and resp.getheader("Content-Type")=="image/png"
        assert resp.read()==(root.parents[1]/"docs/airprint/c10-icon.png").read_bytes()
        c.close()
        print("GET / is static plain text; no job metadata in the page.")
        print('IPP: 4x6/300dpi/URF advertised; 10 exact TSPL jobs (5 chunked); Letter/A4/landscape fit; Create-Job/Send-Document and PWG passed; truncated/oversize/wrong DPI reject with no printer bytes.')
    finally:
        p.terminate()
        p.wait(timeout=4)

with tempfile.TemporaryDirectory() as tmp: run(pathlib.Path(tmp)/'printer.tspl')
