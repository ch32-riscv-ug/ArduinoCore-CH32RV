"""The peer side of test_dns_host.py, run inside `unshare -rn`: makes tap0 at
10.9.0.1, starts the sketch (app_dns.cpp, 10.9.0.2), sends it DNS questions
built by hand and prints one JSON line of results.

  python3 -I dns_driver.py <sketch binary>
"""
import json
import queue
import socket
import struct
import subprocess
import sys
import threading
import time

BINARY = sys.argv[1]
SKETCH = "10.9.0.2"
A, AAAA, IN = 1, 28, 1


def sh(command):
    subprocess.run(command, shell=True, check=True)


sh("ip link set lo up; ip tuntap add dev tap0 mode tap; ip link set tap0 up; ip addr add 10.9.0.1/24 dev tap0")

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


def qname(name):
    return b"".join(bytes([len(label)]) + label.encode() for label in name.split(".")) + b"\0"


def question(name, qtype=A, ident=0x1234, flags=0x0100, extra=b"", counts=(1, 0, 0, 0)):
    return struct.pack(">HHHHHH", ident, flags, *counts) + qname(name) + struct.pack(">HH", qtype, IN) + extra


def ask(port, message, timeout=2.0):
    """The answer's fields, or None when nothing comes back."""
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.settimeout(timeout)
    try:
        s.sendto(message, (SKETCH, port))
        data, _ = s.recvfrom(1024)
    except socket.timeout:
        return None
    finally:
        s.close()
    ident, flags, qd, an, ns, ar = struct.unpack(">HHHHHH", data[:12])
    answer = {"id": ident, "flags": flags, "rcode": flags & 0xF, "qd": qd, "an": an, "ns": ns, "ar": ar,
              "len": len(data), "question": data[12:len(message)].hex()}
    if an:
        rr = data[-16:]
        pointer, rtype, rclass, ttl, rdlen = struct.unpack(">HHHIH", rr[:12])
        answer.update(pointer=pointer, type=rtype, cls=rclass, ttl=ttl, rdlen=rdlen,
                      address=socket.inet_ntoa(rr[12:]))
    return answer


results = {}
results["ip"] = {"ok": wait_for("IP ", 20) is not None}
results["start"] = {"ok": "START 1 captive 1 0" in output, "output": list(output)}


def case(name, port, message, check):
    answer = ask(port, message)
    try:
        ok = bool(check(answer))
    except (KeyError, TypeError):
        ok = False
    results[name] = {"ok": ok, "answer": answer}


def address(ip, ttl):
    return lambda a: (a["rcode"] == 0 and a["an"] == 1 and a["address"] == ip and a["ttl"] == ttl and a["type"] == A
                      and a["cls"] == IN and a["pointer"] == 0xC00C and a["rdlen"] == 4 and a["qd"] == 1
                      and a["ns"] == 0 and a["ar"] == 0 and a["flags"] & 0x8000)


EDNS = b"\0" + struct.pack(">HHIH", 41, 1232, 0, 0)   # an OPT record in the additional section
LONG = ".".join(["a" * 60] * 4)                        # 243 characters
TOO_LONG = ".".join(["a" * 63] * 4 + ["b" * 10])       # 266 characters

case("any_name", 53, question("example.com"), address("10.9.0.2", 60))
case("any_name_case", 53, question("WWW.Some.Thing.Example"), address("10.9.0.2", 60))
case("id_and_rd", 53, question("x.test", ident=0xBEEF, flags=0x0100),
     lambda a: a["id"] == 0xBEEF and a["flags"] & 0x0100 and address("10.9.0.2", 60)(a))
case("no_rd", 53, question("x.test", flags=0x0000), lambda a: not a["flags"] & 0x0100 and a["an"] == 1)
case("question_echoed", 53, question("Echo.Test"),
     lambda a: a["question"] == (qname("Echo.Test") + struct.pack(">HH", A, IN)).hex())
case("aaaa_empty", 53, question("example.com", AAAA), lambda a: a["rcode"] == 0 and a["an"] == 0)
case("edns_dropped", 53, question("example.com", extra=EDNS, counts=(1, 0, 0, 1)),
     lambda a: address("10.9.0.2", 60)(a) and a["len"] == 12 + len(qname("example.com")) + 4 + 16)
case("long_name", 53, question(LONG), address("10.9.0.2", 60))
case("too_long_name", 53, question(TOO_LONG), lambda a: a is None)
case("two_questions", 53, question("a.test", counts=(2, 0, 0, 0)) + qname("b.test") + struct.pack(">HH", A, IN),
     lambda a: a is None)
case("a_response", 53, question("a.test", flags=0x8180), lambda a: a is None)
case("short", 53, b"\x12\x34\x01\x00\x00\x01", lambda a: a is None)
case("cut_name", 53, struct.pack(">HHHHHH", 1, 0x0100, 1, 0, 0, 0) + b"\x07exam", lambda a: a is None)
case("compressed_name", 53, struct.pack(">HHHHHH", 1, 0x0100, 1, 0, 0, 0) + b"\xC0\x0C" + struct.pack(">HH", A, IN),
     lambda a: a is None)
case("status_opcode", 53, question("a.test", flags=0x1000), lambda a: a["rcode"] == 4 and a["an"] == 0)
case("one_name", 5300, question("board.test"), address("10.9.0.7", 30))
case("one_name_case", 5300, question("BOARD.TEST"), address("10.9.0.7", 30))
case("one_name_www", 5300, question("www.board.test"), address("10.9.0.7", 30))
case("one_name_other", 5300, question("other.test"), lambda a: a["rcode"] == 3 and a["an"] == 0)
case("one_name_longer", 5300, question("x.board.test"), lambda a: a["rcode"] == 3 and a["an"] == 0)
case("one_name_aaaa", 5300, question("board.test", AAAA), lambda a: a["rcode"] == 0 and a["an"] == 0)
case("refused", 5301, question("other.test"), lambda a: a["rcode"] == 5 and a["an"] == 0)
case("refused_ours", 5301, question("only.test"), address("10.9.0.8", 60))

c = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
c.sendto(b"S", (SKETCH, 9999))
c.close()
results["stop"] = {"ok": wait_for("STOPPED 0", 10) is not None}
case("stopped_silent", 5300, question("board.test"), lambda a: a is None)
case("others_still_up", 53, question("example.com"), address("10.9.0.2", 60))

results["alive"] = sketch.poll() is None
sketch.kill()
results["sketch_output"] = output[-60:]
print(json.dumps(results))
