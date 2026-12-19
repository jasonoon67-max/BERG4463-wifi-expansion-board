import socket, threading

def handle(c, a):
    print("connected:", a)
    with c:
        while True:
            try:
                d = c.recv(1024)
            except OSError:
                break
            if not d:
                break
            print("rx:", d.decode(errors="replace"), end="")
            c.sendall(b"ACK " + d)
    print("closed:", a)

s = socket.socket()
s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
s.bind(("0.0.0.0", 5000))
s.listen(5)
print("listening on port 5000")
while True:
    c, a = s.accept()
    threading.Thread(target=handle, args=(c, a), daemon=True).start()