"""The peer side of test_http_host.py, run inside `unshare -rn`: makes tap0 at
10.9.0.1, serves HTTP on 10.9.0.1:8080 for the sketch's HTTPClient, starts the
sketch (app_http.cpp, 10.9.0.2), runs each HTTPClient case through its UDP
command port, then talks to its WebServer, and prints one JSON line of results.

  python3 -I http_driver.py <sketch binary>
"""
import base64
import http.client
import http.server
import json
import queue
import socket
import os
import socketserver
import ssl
import subprocess
import sys
import tempfile
import threading
import time

BINARY = sys.argv[1]
SKETCH = "10.9.0.2"


def sh(command):
    subprocess.run(command, shell=True, check=True)


sh("ip link set lo up; ip tuntap add dev tap0 mode tap; ip link set tap0 up; ip addr add 10.9.0.1/24 dev tap0")


def pattern(n):
    return bytes(((i * 7) + (i >> 9)) & 0xFF for i in range(n))


def summary(data):
    s = 0
    for b in data:
        s = (s * 31 + b) & 0xFFFFFFFF
    return f"len={len(data)} sum={s:08x}"


PLAIN = pattern(5000)
BIG = pattern(1 << 20)
CHUNKS = [b"alpha-" * 50, b"beta-" * 300, b"gamma"]
CLOSE_BODY = pattern(3000)


class Handler(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, *args):
        pass

    def setup(self):
        super().setup()
        self.server.connections += 1
        self.number = self.server.connections

    def body(self):
        n = int(self.headers.get("Content-Length") or 0)
        return self.rfile.read(n) if n else b""

    def reply(self, code, data, headers=()):
        self.send_response(code)
        for k, v in headers:
            self.send_header(k, v)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(data)

    def route(self):
        path = self.path
        if path == "/plain":
            return self.reply(200, PLAIN)
        if path == "/big":
            return self.reply(200, BIG)
        if path == "/chunked":
            self.send_response(200)
            self.send_header("Transfer-Encoding", "chunked")
            self.end_headers()
            for c in CHUNKS:
                self.wfile.write(b"%x\r\n" % len(c) + c + b"\r\n")
            self.wfile.write(b"0\r\n\r\n")
            return
        if path == "/close":
            self.send_response(200)
            self.send_header("Connection", "close")
            self.end_headers()
            self.wfile.write(CLOSE_BODY)
            self.close_connection = True
            return
        if path == "/echo":
            data = self.body()
            return self.reply(200, f"method={self.command} body={data.decode()}".encode())
        if path == "/headers":
            return self.reply(200, f"ua={self.headers.get('User-Agent')}".encode(),
                              [("X-Reply", "got-" + str(self.headers.get("X-Ask"))), ("Content-Type", "text/x-test")])
        if path == "/auth":
            want = "Basic " + base64.b64encode(b"user:pass").decode()
            if self.headers.get("Authorization") != want:
                return self.reply(401, b"denied", [("WWW-Authenticate", 'Basic realm="t"')])
            return self.reply(200, b"ok")
        if path == "/redirect":
            self.body()
            return self.reply(302, b"moved", [("Location", "/plain")])
        if path == "/conn":
            return self.reply(200, str(self.number).encode())
        if path == "/longheader":
            return self.reply(200, b"x", [("X-Long", "y" * 2000)])
        if path == "/stall":
            time.sleep(2)
            return
        return self.reply(404, b"missing")

    def do_GET(self):
        self.route()

    do_POST = do_PUT = do_DELETE = do_PATCH = do_HEAD = do_GET


class Server(socketserver.ThreadingMixIn, http.server.HTTPServer):
    daemon_threads = True
    allow_reuse_address = True
    connections = 0


httpd = Server(("10.9.0.1", 8080), Handler)
threading.Thread(target=httpd.serve_forever, daemon=True).start()

# The same routes over TLS on 8443, with a throwaway self-signed ECDSA certificate (the sketch does not check it).
PKI = tempfile.mkdtemp()
subprocess.run(["openssl", "req", "-x509", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:P-256", "-nodes",
                "-keyout", os.path.join(PKI, "key.pem"), "-out", os.path.join(PKI, "cert.pem"), "-days", "1",
                "-subj", "/CN=http-host-test"], check=True, capture_output=True)
tls_context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
tls_context.load_cert_chain(os.path.join(PKI, "cert.pem"), os.path.join(PKI, "key.pem"))
httpsd = Server(("10.9.0.1", 8443), Handler)
httpsd.socket = tls_context.wrap_socket(httpsd.socket, server_side=True)
threading.Thread(target=httpsd.serve_forever, daemon=True).start()

sketch = subprocess.Popen([BINARY], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
lines = queue.Queue()
output = []


def reader():
    for raw in sketch.stdout:
        line = raw.decode(errors="replace").rstrip("\n")
        output.append(line)
        lines.put(line)


threading.Thread(target=reader, daemon=True).start()


def wait_for(prefix, timeout):
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        try:
            line = lines.get(timeout=max(0.01, end - time.monotonic()))
        except queue.Empty:
            break
        if line.startswith(prefix):
            return line
    return None


results = {}
ip = wait_for("IP ", 20)
results["address"] = {"ok": ip == "IP 10.9.0.2", "line": ip}

udp = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)


def client_case(name, expect):
    udp.sendto(f"C {name}".encode(), (SKETCH, 9999))
    line = wait_for(f"HC {name} ", 30)
    got = line[len(f"HC {name} "):] if line else None
    ok = expect(got) if callable(expect) else got == expect
    results[f"client_{name}"] = {"ok": bool(ok), "line": got, "expected": None if callable(expect) else expect}


before = httpd.connections
client_case("get", f"200 {summary(PLAIN)}")
client_case("chunked", f"200 te=chunked {summary(b''.join(CHUNKS))}")
client_case("close", f"200 size=-1 {summary(CLOSE_BODY)}")
client_case("post", "200 method=POST body=posted body")
client_case("put", "200 method=PUT body=put body")
client_case("delete", "200 method=DELETE body=")
client_case("headers", "200 reply=got-question type=text/x-test has=1 n=2 ua=ua-test")
client_case("auth", "200 ok")
client_case("authurl", "200 ok")
client_case("noredirect", "302 location=/plain")
client_case("redirect", f"200 {summary(PLAIN)}")
client_case("redirectpost", f"302 200 {summary(PLAIN)}")
start = httpd.connections
client_case("reuse", lambda got: got is not None and len(set(got.split())) == 1 and got.startswith("200:"))
client_case("noreuse", lambda got: got is not None and len(set(got.split())) == 2)
client_case("stream", f"200 n=5000 {summary(PLAIN)}")
client_case("head", f"200 size=5000 body=0 then=200 {summary(PLAIN)}")
client_case("refused", "-1 connection refused")
client_case("timeout", "-11 read Timeout")
client_case("notfound", "404 missing")
client_case("longline", "-8 too less ram")
client_case("https", "refused")
client_case("tls", f"200 {summary(PLAIN)}")
client_case("big", f"200 n={len(BIG)} {summary(BIG)}".replace("len=", "len=").replace(" sum", " sum"))


def server_case(name, method, path, expect_code, expect_body=None, headers=None, body=None, check=None):
    try:
        c = http.client.HTTPConnection(SKETCH, 80, timeout=10)
        c.request(method, path, body=body, headers=headers or {})
        r = c.getresponse()
        data = r.read().decode(errors="replace")
        ok = r.status == expect_code and (expect_body is None or data == expect_body)
        if check:
            ok = ok and check(r, data)
        results[f"server_{name}"] = {"ok": ok, "status": r.status, "body": data,
                                     "headers": dict(r.getheaders())}
        c.close()
    except Exception as e:
        results[f"server_{name}"] = {"ok": False, "error": repr(e)}


server_case("root", "GET", "/", 200, "hello")
server_case("query", "GET", "/echo?a=1&b=x%20y", 200, "M GET A a=1;b=x y; B ")
server_case("form", "POST", "/echo", 200, "M POST A k=v;n=2; B k=v&n=2",
            headers={"Content-Type": "application/x-www-form-urlencoded"}, body="k=v&n=2")
server_case("plain", "PUT", "/echo", 200, "M PUT A  B raw text", headers={"Content-Type": "text/plain"}, body="raw text")
server_case("braces", "GET", "/users/42/x", 200, "user 42")
server_case("braces_miss", "GET", "/users/42/y", 404, "nope /users/42/y")
server_case("auth_denied", "GET", "/auth", 401,
            check=lambda r, d: r.getheader("WWW-Authenticate", "").startswith("Basic"))
server_case("auth_ok", "GET", "/auth", 200, "welcome",
            headers={"Authorization": "Basic " + base64.b64encode(b"admin:secret").decode()})
server_case("chunked", "GET", "/chunked", 200, "one,two,three",
            check=lambda r, d: r.getheader("Transfer-Encoding") == "chunked")
server_case("header", "GET", "/header", 200, "x-test=abc", headers={"X-Test": "abc"})
server_case("cors", "GET", "/cors", 200, "cors", check=lambda r, d: r.getheader("Access-Control-Allow-Origin") == "*")
server_case("head", "HEAD", "/", 200, "", check=lambda r, d: r.getheader("Content-Length") == "5")
server_case("notfound", "GET", "/nothing", 404, "nope /nothing")
server_case("too_large", "POST", "/echo", 413, body="x" * 5000)
server_case("header_too_large", "GET", "/", 431, headers={"X-Big": "z" * 3000})


def raw_case(name, data, expect_status):
    try:
        s = socket.create_connection((SKETCH, 80), timeout=10)
        s.sendall(data)
        answer = b""
        while chunk := s.recv(4096):
            answer += chunk
        s.close()
        status = answer.split(b"\r\n", 1)[0].decode(errors="replace")
        results[f"server_{name}"] = {"ok": status == expect_status, "status": status}
    except OSError as e:
        results[f"server_{name}"] = {"ok": False, "error": repr(e)}


raw_case("bad_request", b"NONSENSE\r\n\r\n", "HTTP/1.1 400 Bad Request")
# A client that connects and says nothing must not hold the server: the next request is served.
try:
    idle = socket.create_connection((SKETCH, 80), timeout=10)
    server_case("after_idle", "GET", "/", 200, "hello")
    idle.close()
except OSError as e:
    results["server_after_idle"] = {"ok": False, "error": repr(e)}

results["alive"] = sketch.poll() is None
sketch.kill()
results["sketch_output"] = output[-60:]
print(json.dumps(results))
