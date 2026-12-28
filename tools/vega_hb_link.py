#!/usr/bin/env python3
"""HB Link Life worker adapter, using Vega's paired authenticated TLS console."""
import argparse
import ipaddress
from pathlib import Path
import re
import subprocess
import sys

def reference(rows):
    if not 3<=len(rows)<=10:raise ValueError("Expected 3–10 halo-inclusive rows")
    def cell(x,y):
        return (rows[y]>>x)&1 if 0<=x<8 and 0<=y<len(rows) else 0
    out=[]
    for y in range(1,len(rows)-1):
        row=0
        for x in range(8):
            count=sum(cell(x+dx,y+dy) for dx in (-1,0,1) for dy in (-1,0,1) if dx or dy)
            if count==3 or count==2 and cell(x,y):row|=1<<x
        out.append(row)
    return bytes(out)

def compute(host,rows,runner=subprocess.run):
    expected=reference(rows)
    address=ipaddress.IPv4Address(host)
    if not any(address in ipaddress.IPv4Network(n) for n in ("10.0.0.0/8","172.16.0.0/12","192.168.0.0/16")):
        raise ValueError("Choose explicit private LAN Vega address")
    client=Path(__file__).with_name("vega_remote.py")
    call=runner([sys.executable,str(client),str(address),"HBLIFE",rows.hex(),"--tls","--keychain"],capture_output=True,text=True,timeout=30)
    if call.returncode:raise RuntimeError("Paired Vega TLS worker failed")
    found=re.findall(r"(?m)^HBLIFE ([0-9a-fA-F]+)\r?$",call.stdout)
    if len(found)!=1 or len(found[0])!=2*len(expected):raise ValueError("Malformed worker response")
    result=bytes.fromhex(found[0])
    if result!=expected:raise ValueError("Incorrect worker result; generation not committed")
    return result

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host",required=True);parser.add_argument("rows")
    args=parser.parse_args();print("HBLIFE "+compute(args.host,bytes.fromhex(args.rows)).hex())
if __name__=="__main__":main()
