"""eth.ota (cases eth-ota and eth-ota-loader): ArduinoOTA takes a new sketch over this core's Ethernet from
`ch32rv ota flash` and from arduino-cli's upload to the board's ch32rv-ota:// port
(tests/sketch_support/eth_update/eth_update.ino), without and with the Remote Update loader (eth-ota-loader's
build turns Tools > Remote Update on).

The images are the case's own .bin with the sketch's 16-character tag rewritten; the tag the board reports tells
which image runs.

- `ch32rv ota list` finds the board, as this chip.
- A wrong password: exit 15, onError(OTA_AUTH_ERROR), the sketch unchanged.
- `ch32rv ota flash` with the password: the board restarts with the new tag; onStart, onProgress and onEnd ran
  (asked before the restart is not possible, so the next upload's refusal shows the counters start again).
- arduino-cli upload with Tools > Erase All Flash on, which this route cannot do: refused (ch32rv's exit 24) before
  anything is sent, the sketch unchanged.
- arduino-cli upload of the case's build to ch32rv-ota://<address>: the first tag again.
- With a ch32rv that reads HELLO's sketch fields (`ota list` shows a state): the upload says the new sketch runs,
  the same image again is skipped, an image over the capacity is refused before anything is sent (exit 24), and
  with the loader an image that never starts is exit 50 with the sketch before running again.

How many requests were sent again is recorded, not judged (a frame lost on the way is the protocol's to repair).
The board's RJ45 and this host must share a broadcast domain with a DHCP server, as for eth."""
import json
import os
import pathlib
import secrets
import subprocess
import sys
import time
sys.path.insert(0, str(pathlib.Path(__file__).parent))   # bench_ready.py, test_eth_update.py are staged beside
import bench_ready  # noqa: E402,F401
from test_eth_update import Board, FIRST, CONFIRMED, NO_RECORD, ask, built_image, settings, tagged  # noqa: E402
from harness.workspace import tool_paths  # noqa: E402

PASSWORD = "bench"
OTA_AUTH_ERROR = 0
EXIT_AUTH, EXIT_TOO_LARGE, EXIT_CANNOT_ERASE, EXIT_NOT_RUNNING = 15, 24, 24, 50


def ch32rv(tool, *args, password=PASSWORD, timeout=180):
    env = dict(os.environ)
    env.pop("CH32RV_OTA_PASSWORD", None)
    if password is not None:
        env["CH32RV_OTA_PASSWORD"] = password
    done = subprocess.run([str(tool), *args, "--json"], capture_output=True, text=True, timeout=timeout, env=env)
    lines = [l for l in done.stdout.splitlines() if l.startswith("{")]
    return done.returncode, (json.loads(lines[-1]) if lines else {}), done.stdout + done.stderr


def counters(dut):
    m = ask(dut, "ota", rb"OTA (\d+) (\d+) (\d+) (-?\d+) (\d+)")
    return dict(starts=int(m.group(1)), ends=int(m.group(2)), errors=int(m.group(3)), last=int(m.group(4)),
                progress=int(m.group(5)))


def test_eth_ota(dut, record_property):
    case_dir = pathlib.Path(__file__).parent
    case = settings(__file__)
    loader = case["case"] == "eth-ota-loader"
    tool = tool_paths()[0]
    image = built_image(case_dir)
    board = Board(dut, case["build_id"])
    board.boot()
    record_property("board_ip", board.ip)
    record_property("image_bytes", len(image))
    first = board.info()
    assert first["tag"] == FIRST and first["state"] == NO_RECORD
    device = f"ch32rv-ota://{board.ip}"
    work = case_dir / "ota"
    work.mkdir(exist_ok=True)

    def file_for(tag, extra=0):
        path = work / f"{case['target']['chip']}-{tag}.bin"
        path.write_bytes(tagged(image, tag) + b"\xff" * extra)
        return path

    def flash(path, **kw):
        t0 = time.monotonic()
        code, out, text = ch32rv(tool, "ota", "flash", "--device", device, "--non-interactive", "--progress", "none",
                                 str(path), **kw)
        return code, out, text, round(time.monotonic() - t0, 1)

    def restarted():
        """The start after an upload, then the board ready again. A ch32rv that does not wait for the new sketch
        returns while the one before still answers, so the start line comes first."""
        dut.expect(rb"STARTUP \S+\r?\n", timeout=120)
        board.boot()

    # The board among those that answer, as this chip.
    before = board.mac()        # its fifth number counts link-ups: one more after a miss is a link that dropped meanwhile
    code, out, text = ch32rv(tool, "ota", "list")
    assert code == 0, text
    found = [b for b in out["result"]["boards"] if b["address"] == device]
    assert found, f"ota list does not show {device}: {text}\nbefore: {before}\n" + "\n".join(board.mac_state())
    assert found[0]["sku"] == case["target"]["chip"], found[0]
    assert found[0]["password"] is True
    reads_sketch = "state" in found[0]          # a ch32rv that reads HELLO's sketch fields
    record_property("listed", json.dumps(found[0]))
    if reads_sketch:
        assert found[0]["sketch_bytes"] > 0 and found[0]["capacity"] >= len(image), found[0]
        assert found[0]["state"] == "unrecorded" and found[0]["can_rollback"] is False, found[0]

    # A wrong password.
    tag_a = "A" + secrets.token_hex(8)[:15]
    code, out, text, _ = flash(file_for(tag_a), password="not-" + PASSWORD)
    assert code == EXIT_AUTH, f"a wrong password: exit {code}\n{text}"
    c = counters(dut)
    assert (c["errors"], c["last"], c["starts"]) == (1, OTA_AUTH_ERROR, 0), f"after a wrong password: {c}"
    assert board.info()["tag"] == FIRST

    # An upload.
    code, out, text, seconds = flash(file_for(tag_a))
    assert code == 0 and out.get("ok") is True, f"ota flash: exit {code}\n{text}"
    result = out["result"]["flash"]
    record_property("flash", json.dumps(dict(result, wall=seconds)))
    if reads_sketch:
        assert result["running"] is True, f"the tool did not see the new sketch run: {result}"
        assert result["state"] == ("confirmed" if loader else "unrecorded"), result
    restarted()
    a = board.info()
    assert a["tag"] == tag_a, "the uploaded image does not run"
    assert a["state"] == (CONFIRMED if loader else NO_RECORD) and a["can_roll_back"] == (1 if loader else 0), a
    assert counters(dut)["starts"] == 0          # a new start: the counters are this sketch's

    if reads_sketch:
        # The same image again: nothing is sent.
        code, out, text, seconds = flash(file_for(tag_a))
        assert code == 0 and out["result"]["flash"]["skipped"] is True, f"the same image again: exit {code}\n{text}"
        assert counters(dut)["starts"] == 0, "the same image was sent again"
        # Over the capacity: refused before anything is sent.
        code, out, text, _ = flash(file_for("B" * 16, extra=a["capacity"]))
        assert code == EXIT_TOO_LARGE, f"an image over the capacity: exit {code}\n{text}"
        assert counters(dut)["starts"] == 0

    def arduino_upload(fqbn):
        command = ["arduino-cli", "upload", "-p", device, "--protocol", "ch32rv-ota", "-b", fqbn,
                   "--upload-field", f"password={PASSWORD}", "--discovery-timeout", "10s",
                   "--input-dir", str(next(case_dir.rglob("*.ino.bin")).parent), str(case_dir)]
        done = subprocess.run(command, capture_output=True, text=True, timeout=240)
        return done, done.stdout + done.stderr

    # Erase All Flash, which a running sketch cannot do to itself: refused, not left out.
    fqbn = case["target"]["fqbn"]
    done, out_text = arduino_upload(fqbn + ("," if fqbn.count(":") > 2 else ":") + "erase=all")
    assert done.returncode != 0 and f"exit status {EXIT_CANNOT_ERASE}" in out_text, \
        f"Erase All Flash over the network was not refused:\n{out_text}"
    assert counters(dut)["starts"] == 0 and board.info()["tag"] == a["tag"], "the refused upload was sent"

    # arduino-cli's upload of the case's own build: the first tag again.
    t0 = time.monotonic()
    done, out_text = arduino_upload(fqbn)
    record_property("upload", json.dumps(dict(seconds=round(time.monotonic() - t0, 1),
                                              last=out_text.strip().splitlines()[-1] if out_text.strip() else "")))
    assert done.returncode == 0, f"arduino-cli upload to {device} failed:\n{out_text}"
    restarted()
    back = board.info()
    assert back["tag"] == FIRST, "arduino-cli's upload did not install the case's build"

    if loader and reads_sketch:
        # An image that never starts: the loader brings the sketch before back, and the tool says so.
        code, out, text, seconds = flash(file_for("H" + secrets.token_hex(8)[:15]))
        record_property("never_starts", json.dumps(dict(exit=code, wall=seconds)))
        assert code == EXIT_NOT_RUNNING, f"an image that never starts: exit {code}\n{text}"
        restarted()
        after = board.info()
        assert (after["tag"], after["trial"]) == (FIRST, 0), f"after an image that never starts: {after}"
