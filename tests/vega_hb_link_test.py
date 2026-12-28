import pathlib,sys,subprocess
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/"tools"))
from vega_hb_link import compute,reference
rows=bytes.fromhex("0004080e00")
def mock(args,**kwargs):
    assert "--tls" in args and "--keychain" in args and rows.hex() in args
    return subprocess.CompletedProcess(args,0,"Vega authenticated.\nHBLIFE "+reference(rows).hex()+"\n","")
assert compute("192.168.1.5",rows,mock)==reference(rows)
for bad in ("HBLIFE ffffff\n","HBLIFE 00\n","HBLIFE 000000\nHBLIFE 000000\n"):
    try:compute("192.168.1.5",rows,lambda args,**kw:subprocess.CompletedProcess(args,0,bad,""))
    except ValueError:pass
    else:raise AssertionError(bad)
print("HB Link authenticated worker adapter contract passed")
