"""eth.http (case eth-http): the bundled HTTPClient and WebServer on this core's Ethernet
(tests/sketch_support/eth_http/eth_http.ino).

- HTTPClient: GETs 200 KiB with a Content-Length and 200 KiB chunked from a server this test runs (status, length
  and CRC-32 of what writeToStream() handed over), and POSTs a body the server sends back.
- WebServer on the DUT's port 80: GET /hello, POST /echo, a {} path argument and the 404 page, asked from here,
  then a request on a fresh connection while another is held open without a request.

The board's RJ45 and this host must share a broadcast domain with a DHCP server, as for eth."""
import http.client
import http.server
import json
import pathlib
import re
import secrets
import socket
import socketserver
import subprocess
import threading
import time
import zlib
import sys
sys.path.insert(0, str(pathlib.Path(__file__).parent))   # bench_ready.py is staged beside the test (run_hardware.py)
import bench_ready  # noqa: E402


def settings(test_file):
    return json.loads(pathlib.Path(test_file).with_name("case.json").read_text())


def ask(dut, line, reply, timeout=10):
    dut.write(line)
    return dut.expect(reply + rb"\r?\n", timeout=timeout)


def route_to(ip):
    out = subprocess.run(["ip", "-4", "-o", "route", "get", ip], capture_output=True, text=True, check=True).stdout
    dev = re.search(r"\bdev (\S+)", out).group(1)
    src = re.search(r"\bsrc (\S+)", out).group(1)
    mac = pathlib.Path(f"/sys/class/net/{dev}/address").read_text().strip()
    return dev, src, mac


BODY = secrets.token_bytes(4096) * 50          # 200 KiB


class Handler(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def do_GET(self):
        if self.path == "/chunked":
            self.send_response(200)
            self.send_header("Transfer-Encoding", "chunked")
            self.send_header("Connection", "close")
            self.end_headers()
            for at in range(0, len(BODY), 3000):
                piece = BODY[at:at + 3000]
                self.wfile.write(b"%x\r\n" % len(piece) + piece + b"\r\n")
            self.wfile.write(b"0\r\n\r\n")
            return
        self.send_response(200)
        self.send_header("Content-Length", str(len(BODY)))
        self.send_header("Connection", "close")
        self.end_headers()
        self.wfile.write(BODY)

    def do_POST(self):
        body = self.rfile.read(int(self.headers.get("Content-Length", 0)))
        self.send_response(201)
        self.send_header("Content-Type", "text/plain")
        self.send_header("Content-Length", str(len(body) + 5))
        self.send_header("Connection", "close")
        self.end_headers()
        self.wfile.write(b"got: " + body)

    def log_message(self, *args):
        pass


class Server(socketserver.ThreadingMixIn, http.server.HTTPServer):
    daemon_threads = True
    allow_reuse_address = True


def request(ip, method, path, body=None):
    c = http.client.HTTPConnection(ip, 80, timeout=10)
    try:
        c.request(method, path, body=body, headers={"Content-Type": "text/plain"} if body else {})
        r = c.getresponse()
        return r.status, r.read()
    finally:
        c.close()


def test_eth_http(dut, record_property):
    build_id = settings(__file__)["build_id"]
    nonce = secrets.token_hex(4)
    m = bench_ready.ready(dut, rb" (\S+) (\d)", nonce=nonce)
    assert m.group(1).decode() == build_id, "the DUT runs another build"
    assert m.group(2) == b"1", "ETH.begin() failed"
    deadline = time.monotonic() + 20
    while True:
        ip = ask(dut, "ip", rb"IP (\S+)").group(1).decode()
        if ip != "0.0.0.0" or time.monotonic() > deadline:
            break
        time.sleep(0.5)
    assert ip != "0.0.0.0", "no address from DHCP"
    _, host_ip, host_mac = route_to(ip)
    record_property("board_ip", ip)
    assert ask(dut, f"pin {host_ip} {host_mac}", rb"PIN (-?\d+)").group(1) == b"0"

    # HTTPClient against this host.
    server = Server((host_ip, 0), Handler)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    base = f"http://{host_ip}:{server.server_port}"
    try:
        for path, length in (("/body", len(BODY)), ("/chunked", -1)):
            m = ask(dut, f"hget {base}{path}", rb"HGET (-?\d+) (-?\d+) (\d+) ([0-9a-f]{8})", timeout=60)
            got = (int(m.group(1)), int(m.group(2)), int(m.group(3)), int(m.group(4), 16))
            assert got == (200, length, len(BODY), zlib.crc32(BODY)), f"{path}: {m.group(0)!r}"
        body = f"post-{secrets.token_hex(6)}"
        m = ask(dut, f"hpost {base}/in {body}", rb"HPOST (-?\d+) ([^\r\n]*)", timeout=30)
        assert m.group(1, 2) == (b"201", f"got: {body}".encode())
    finally:
        server.shutdown()

    # WebServer on the DUT.
    assert request(ip, "GET", "/hello") == (200, b"hello from ch32rv")
    payload = secrets.token_hex(64).encode()
    assert request(ip, "POST", "/echo", payload) == (200, payload)
    assert request(ip, "GET", "/users/42") == (200, b"user 42")
    assert request(ip, "GET", "/nothing") == (404, b"missing /nothing")
    # A connection that never sends a request must not lock the next one out: it waits (queued), then is answered
    # once the idle one is dropped.
    idle = socket.create_connection((ip, 80), timeout=10)
    try:
        time.sleep(0.5)
        t0 = time.monotonic()
        assert request(ip, "GET", "/hello") == (200, b"hello from ch32rv")
        record_property("after_idle_s", round(time.monotonic() - t0, 2))
    finally:
        idle.close()
