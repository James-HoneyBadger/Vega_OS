import pathlib,sys,socket,threading
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/"tools"))
from vega_peer_demo import allowed_bind,session
assert allowed_bind("127.0.0.1")=="127.0.0.1"
assert allowed_bind("192.168.1.2")=="192.168.1.2"
for address in ("0.0.0.0","8.8.8.8"):
    try:allowed_bind(address)
    except ValueError:pass
    else:raise AssertionError(address)
with socket.socket() as listener:
    listener.bind(("127.0.0.1",0));listener.listen(1)
    def server():
        conn,_=listener.accept()
        with conn:session(conn)
    t=threading.Thread(target=server);t.start()
    with socket.create_connection(listener.getsockname(),timeout=3) as peer:
        f=peer.makefile("rb")
        assert f.readline().startswith(b"Vega peer")
        peer.sendall(b"Hello Vega!\r\n");assert f.readline()==b"Vega says: Hello Vega!\r\n"
        peer.sendall(b"QUIT\r\n");assert f.readline()==b"BYE\r\n"
        f.close()
    t.join(3);assert not t.is_alive()
print("Vega peer loopback checks passed")
