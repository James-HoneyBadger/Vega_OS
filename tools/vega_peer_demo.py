#!/usr/bin/env python3
"""One-session text echo peer for Vega TCPTERM; no shell or filesystem access."""
import argparse
import ipaddress
import socket

def allowed_bind(value):
    addr=ipaddress.IPv4Address(value)
    if addr.is_loopback or any(addr in ipaddress.IPv4Network(n) for n in ("10.0.0.0/8","172.16.0.0/12","192.168.0.0/16")):
        return str(addr)
    raise ValueError("Specify loopback or your private LAN IPv4 address.")

def session(peer):
    peer.settimeout(30)
    peer.sendall(b"Vega peer demo - send a line, QUIT ends session\r\n")
    line=bytearray()
    for _ in range(65536):
        b=peer.recv(1)
        if not b:
            return
        if b==b"\r":
            continue
        if b==b"\n":
            if line.upper()==b"QUIT":
                peer.sendall(b"BYE\r\n")
                return
            peer.sendall(b"Vega says: "+line+b"\r\n")
            line.clear()
        elif 32<=b[0]<=126:
            if len(line)>=128:
                peer.sendall(b"Line too long; closing.\r\n")
                return
            line.extend(b)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--bind",default="127.0.0.1")
    p.add_argument("--port",type=int,default=8765)
    a=p.parse_args()
    try:
        addr=allowed_bind(a.bind)
    except ValueError as exc:
        p.error(str(exc))
    if not 1<=a.port<=65535:
        p.error("Port must be 1-65535.")
    with socket.socket(socket.AF_INET,socket.SOCK_STREAM) as listener:
        listener.bind((addr,a.port))
        listener.listen(1)
        listener.settimeout(120)
        print(f"Waiting for one peer at {addr}:{a.port}",flush=True)
        try:
            peer,_=listener.accept()
            with peer:
                session(peer)
        except (TimeoutError,ConnectionError):
            print("Peer session ended.")
if __name__=="__main__":
    main()
