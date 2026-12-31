"""eth.update (cases eth-update and eth-update-loader): HTTPUpdate replaces the running sketch over this core's
Ethernet (tests/sketch_support/eth_update/eth_update.ino), without and with the Remote Update loader (Tools >
Remote Update, which eth-update-loader's build turns on).

The images are the case's own .bin with the sketch's 16-character tag rewritten, served by this test; the tag the
board reports tells which image runs.

- Refused, the sketch and its tag unchanged: a 404, a 304 for the version sent, a length over Update.capacity(),
  bytes that are no sketch, a body cut in the middle, a shorter file whose length is right (the image holds its own).
- An image received with rebootOnUpdate(false) is pending and is not installed by a reset that is no
  CH32RV.restart(): an NRST pulse where the probe labels <port>.nrst, otherwise the watchdog.
- An update, sent chunked: the board restarts with the new tag.
- An update written by pieces at their offsets (beginRandomAccess() / writeAt()) under a 300 ms watchdog the
  sketch feeds only between the calls.
- Without the loader: no previous sketch (canRollBack() false, rollBack() refused).
- A CH32RV_NOINIT variable keeps its value through CH32RV.restart(), and with the loader also in a sketch the
  loader installed and through the reset after confirm(): the loader runs at every start, and with no work it
  leaves the RAM alone.
- With the loader: the new sketch is confirmed and can roll back; rollBack() brings the previous one back; an image
  that confirms later (updateConfirmLater()) is on trial and a reset before confirm() brings the previous one
  back; after confirm() a reset keeps it; an image that stops before setup() is replaced by the previous one with
  nobody's help (the loader's watchdog); keepPrevious(false) leaves nothing to roll back to.

The board's RJ45 and this host must share a broadcast domain with a DHCP server, as for eth."""
import http.server
import json
import pathlib
import re
import secrets
import socketserver
import subprocess
import threading
import time
import sys
sys.path.insert(0, str(pathlib.Path(__file__).parent))   # bench_ready.py is staged beside the test (run_hardware.py)
import bench_ready  # noqa: E402

FAILED, NO_UPDATES, OK = 0, 1, 2            # HTTPUpdateResult
TOO_LESS_SPACE, FILE_NOT_FOUND = -100, -102  # HTTP_UE_*
CONFIRMED, TRIAL, NO_RECORD = 0, 1, 255      # ch32rv_update_state()
SIZE = 5                                     # UPDATE_ERROR_SIZE
MARK = b"UPDTAG="
FIRST = "0" * 16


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


def built_image(case_dir):
    images = sorted(case_dir.rglob("*.ino.bin"))
    assert images, f"no built image under {case_dir}"
    image = images[0].read_bytes()
    assert image.count(MARK + FIRST.encode()) == 1, "the sketch's tag is not in the image exactly once"
    return image


def tagged(image, tag):
    assert len(tag) == 16
    return image.replace(MARK + FIRST.encode(), MARK + tag.encode())


class Handler(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def do_GET(self):
        s = self.server
        kind, _, tag = self.path.strip("/").partition("/")
        s.seen.append((self.path, self.headers.get("If-None-Match")))
        if kind == "same" and self.headers.get("If-None-Match") == '"current"':
            self.send_response(304)
            self.send_header("Connection", "close")
            self.end_headers()
            return
        if kind == "big":
            self.send_response(200)
            self.send_header("Content-Length", str(s.capacity + 1))
            self.send_header("Connection", "close")
            self.end_headers()
            return
        if kind == "garbage":
            body = secrets.token_bytes(len(s.image))
        elif kind in ("img", "chunked", "cut", "short"):
            body = tagged(s.image, tag)
            if kind == "short":
                body = body[:len(body) * 3 // 4]
        else:
            self.send_response(404)
            self.send_header("Content-Length", "0")
            self.send_header("Connection", "close")
            self.end_headers()
            return
        self.send_response(200)
        if kind == "chunked":
            self.send_header("Transfer-Encoding", "chunked")
        else:
            self.send_header("Content-Length", str(len(body)))
        self.send_header("Connection", "close")
        self.end_headers()
        if kind == "chunked":
            for at in range(0, len(body), 3000):
                piece = body[at:at + 3000]
                self.wfile.write(b"%x\r\n" % len(piece) + piece + b"\r\n")
            self.wfile.write(b"0\r\n\r\n")
        elif kind == "cut":
            self.wfile.write(body[:len(body) // 2])
        else:
            self.wfile.write(body)

    def log_message(self, *args):
        pass


class Server(socketserver.ThreadingMixIn, http.server.HTTPServer):
    daemon_threads = True
    allow_reuse_address = True

    def handle_error(self, request, client_address):
        pass    # the board closes a body it refuses (garbage) while this still sends


class Board:
    def __init__(self, dut, build_id):
        self.dut, self.build_id = dut, build_id
        self.ip = self.host_ip = None

    def boot(self, timeout=90):
        """After a start: READY, an address, this host pinned in its ARP table."""
        m = bench_ready.ready(self.dut, rb" (\S+) (\d)", timeout=timeout)
        assert m.group(1).decode() == self.build_id, "the DUT runs another build"
        assert m.group(2) == b"1", "ETH.begin() failed"
        deadline = time.monotonic() + 20
        while True:
            ip = ask(self.dut, "ip", rb"IP (\S+)").group(1).decode()
            if ip != "0.0.0.0" or time.monotonic() > deadline:
                break
            time.sleep(0.5)
        assert ip != "0.0.0.0", "no address from DHCP"
        _, host_ip, host_mac = route_to(ip)
        assert ask(self.dut, f"pin {host_ip} {host_mac}", rb"PIN (-?\d+)").group(1) == b"0"
        self.ip, self.host_ip = ip, host_ip

    def info(self):
        m = ask(self.dut, "info", rb"INFO (\S{16}) (\d+) (\d) (\d) (\d+) (\d)")
        return dict(tag=m.group(1).decode(), state=int(m.group(2)), trial=int(m.group(3)), can_roll_back=int(m.group(4)),
                    capacity=int(m.group(5)), pending=int(m.group(6)))

    def update_answer(self, url, stay=False):
        """An update that answers: (result, getLastError())."""
        m = ask(self.dut, f"update {url}{' stay' if stay else ''}", rb"UPDATE (-?\d+) (-?\d+)", timeout=90)
        return int(m.group(1)), int(m.group(2))

    def update_restart(self, url):
        """An update that installs: the board restarts; -> seconds until it answers again."""
        t0 = time.monotonic()
        self.dut.write(f"update {url}")
        m = self.dut.expect(rb"(STARTUP \S+|UPDATE -?\d+ -?\d+)\r?\n", timeout=120)
        if m.group(1).startswith(b"UPDATE"):
            seen = [m.group(1).decode()] + self.mac_state()
            raise AssertionError("the update did not install:\n" + "\n".join(seen))
        self.boot()
        return round(time.monotonic() - t0, 1)

    def mac(self):
        return ask(self.dut, "mac", rb"(MAC [^\r\n]*)").group(1).decode()

    def mac_state(self):
        """For a transfer that stopped: what the MAC says, twice, whether the board still hears, the MAC again."""
        seen = []
        for _ in range(2):
            seen.append(self.mac())
            time.sleep(1.0)
        ping = subprocess.run(["ping", "-c", "3", "-W", "1", self.ip], capture_output=True, text=True)
        seen.append(ping.stdout.strip().splitlines()[-2] if ping.stdout.strip() else "no ping output")
        seen.append(self.mac())
        return seen

    def noinit(self, value):
        """What the sketch's CH32RV_NOINIT variable held; it holds `value` from now on."""
        return int(ask(self.dut, f"noinit {value:x}", rb"NOINIT ([0-9a-f]{8})").group(1), 16)

    def keeps_noinit(self, reset):
        value = secrets.randbits(32) | 1
        self.noinit(value)
        reset()
        held = self.noinit(0)
        assert held == value, f"a CH32RV_NOINIT variable did not survive the reset: {held:#010x}, not {value:#010x}"

    def restarted(self, command):
        self.dut.write(command)
        self.dut.expect(rb"STARTUP \S+\r?\n", timeout=120)
        self.boot()


def pulse_nrst(request, nrst):
    from oep_client import core
    from oep_client.fixture import Gpio
    host = request.getfixturevalue("oep_host").host
    gpio = Gpio(host)
    core.plan_apply(host, [(gpio.fn, 1, nrst)])
    try:
        gpio.pulse_low(nrst, 0.02)
    finally:
        core.plan_release(host, [gpio.fn])


def test_eth_update(dut, request, record_property):
    case_dir = pathlib.Path(__file__).parent
    case = settings(__file__)
    loader = case["case"] == "eth-update-loader"
    nrst = case["target"].get("nrst_channel")
    image = built_image(case_dir)
    board = Board(dut, case["build_id"])
    board.boot()
    record_property("board_ip", board.ip)
    first = board.info()
    record_property("image_bytes", len(image))
    record_property("first", json.dumps(first))
    assert first["tag"] == FIRST
    # A sketch a probe wrote has no record of the loader's: NO_RECORD with the loader too.
    assert first["state"] == NO_RECORD, f"right after the upload the state is {first['state']}"
    assert not first["can_roll_back"] and not first["trial"] and not first["pending"]
    assert first["capacity"] >= len(image), "the image does not fit Update.capacity()"

    def reset_board():
        """A reset that is not CH32RV.restart(): an NRST pulse where the probe has the line, otherwise the watchdog."""
        if nrst is None:
            board.restarted("hang")
            return
        pulse_nrst(request, nrst)
        time.sleep(0.3)
        board.boot()

    board.keeps_noinit(lambda: board.restarted("restart"))

    server = Server((board.host_ip, 0), Handler)
    server.image, server.capacity, server.seen = image, first["capacity"], []
    threading.Thread(target=server.serve_forever, daemon=True).start()
    base = f"http://{board.host_ip}:{server.server_port}"
    times = {}
    try:
        # Refused: the sketch goes on, nothing is pending.
        assert board.update_answer(f"{base}/missing") == (FAILED, FILE_NOT_FOUND)
        assert board.update_answer(f"{base}/same") == (NO_UPDATES, 0)
        assert ("/same", '"current"') in server.seen, "the version did not come as If-None-Match"
        assert board.update_answer(f"{base}/big") == (FAILED, TOO_LESS_SPACE)
        result, error = board.update_answer(f"{base}/garbage")
        assert result == FAILED and error > 0, f"an image that is no sketch: {result} {error}"
        record_property("garbage_error", error)
        result, error = board.update_answer(f"{base}/cut/{'C' * 16}")
        assert result == FAILED and error != 0, f"a body cut in the middle: {result} {error}"
        record_property("cut_error", error)
        assert board.update_answer(f"{base}/short/{'S' * 16}") == (FAILED, SIZE), "an image shorter than it says"
        after = board.info()
        assert (after["tag"], after["pending"]) == (FIRST, 0)

        # Received but not restarted: pending, and a reset that is no restart does not install it.
        assert board.update_answer(f"{base}/img/{'P' * 16}", stay=True) == (OK, 0)
        assert board.info()["pending"] == 1
        reset_board()
        after = board.info()
        record_property("reset_by", "nrst" if nrst is not None else "watchdog")
        record_property("after_reset_pending", after["pending"])
        assert after["tag"] == FIRST, "a reset that is no restart installed the pending image"

        # An update, chunked.
        tag_a = "A" + secrets.token_hex(8)[:15]
        times["update"] = board.update_restart(f"{base}/chunked/{tag_a}")
        a = board.info()
        assert a["tag"] == tag_a, "the new image does not run"
        assert a["pending"] == 0
        if loader:
            assert (a["state"], a["trial"], a["can_roll_back"]) == (CONFIRMED, 0, 1), f"after an update: {a}"
            board.keeps_noinit(lambda: board.restarted("restart"))
        else:
            assert (a["state"], a["can_roll_back"]) == (NO_RECORD, 0)
            assert ask(dut, "rollback", rb"ROLLBACK (\d)").group(1) == b"0"

        # Pieces at their offsets (beginRandomAccess() / writeAt(), what UF2 uses) under a 300 ms watchdog: the
        # erase of the whole size at the start outlasts it and feeds it itself.
        tag_r = "R" + secrets.token_hex(8)[:15]
        t0 = time.monotonic()
        m = ask(dut, f"random {base}/img/{tag_r}", rb"RANDOM (\d) (-?\d+) (\d+)", timeout=90)
        assert (m.group(1), int(m.group(3))) == (b"1", len(image)), f"the update by pieces: {m.group(0)!r}"
        m = dut.expect(rb"STARTUP (\S+)\r?\n", timeout=120)
        board.boot()
        times["pieces"] = round(time.monotonic() - t0, 1)
        r = board.info()
        assert r["tag"] == tag_r, "the image written by pieces does not run"
        if not loader:
            return
        assert (r["state"], r["can_roll_back"]) == (CONFIRMED, 1), f"after the update by pieces: {r}"

        # rollBack(): the sketch before again.
        t0 = time.monotonic()
        board.restarted("rollback")
        times["rollback"] = round(time.monotonic() - t0, 1)
        back = board.info()
        assert back["tag"] == tag_a, "rollBack() did not bring the previous sketch back"
        record_property("after_rollback", json.dumps(back))

        # On trial, reset before confirm(): the previous sketch again.
        tag_l = "L" + secrets.token_hex(8)[:15]
        times["trial"] = board.update_restart(f"{base}/img/{tag_l}")
        trial = board.info()
        assert (trial["tag"], trial["state"], trial["trial"]) == (tag_l, TRIAL, 1), f"on trial: {trial}"
        reset_board()
        back = board.info()
        assert (back["tag"], back["trial"]) == (tag_a, 0), "a reset on trial did not bring the previous sketch back"

        # On trial, confirm(), reset: it stays.
        board.update_restart(f"{base}/img/{tag_l}")
        assert board.info()["trial"] == 1
        assert ask(dut, "confirm", rb"CONFIRM (\d)").group(1) == b"0"
        board.keeps_noinit(reset_board)
        kept = board.info()
        assert (kept["tag"], kept["state"], kept["can_roll_back"]) == (tag_l, CONFIRMED, 1), f"after confirm(): {kept}"

        # Stops before setup(): back to the one before, the loader's watchdog alone.
        tag_e = "E" + secrets.token_hex(8)[:15]
        times["stops_early"] = board.update_restart(f"{base}/img/{tag_e}")
        back = board.info()
        assert (back["tag"], back["state"], back["trial"]) == (tag_l, CONFIRMED, 0), f"after a sketch that stops: {back}"

        # keepPrevious(false): nothing to roll back to.
        tag_b = "B" + secrets.token_hex(8)[:15]
        assert ask(dut, "keep 0", rb"KEEP (\d)").group(1) == b"0"
        times["no_previous"] = board.update_restart(f"{base}/img/{tag_b}")
        b = board.info()
        assert (b["tag"], b["state"], b["can_roll_back"]) == (tag_b, CONFIRMED, 0), f"after keepPrevious(false): {b}"
        assert ask(dut, "rollback", rb"ROLLBACK (\d)").group(1) == b"0"
    finally:
        record_property("seconds", json.dumps(times))
        server.shutdown()
