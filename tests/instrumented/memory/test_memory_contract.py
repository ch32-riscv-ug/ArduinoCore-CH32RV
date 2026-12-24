"""memory (case memory): the sizes CH32RV reports for the chip's memory, with no wiring
(tests/sketch_support/memory/memory.ino). The host knows no sizes: it checks how they relate and records them.

memory.sizes: getRamChipSize() is whole KiB and at least getRamSize() (the chip holds what the build links; more
where the menu's part has less RAM than the chip); getFreeStack() is inside getStackSize(); getMaxAllocHeap() is at
most getFreeHeap(), which is at most getHeapSize(); getMinFreeHeap() falls by a block taken from the heap's end, stays
there when the block is given back, and is at most what getFreeHeap() said meanwhile.

memory.alloc: in seven states of the heap (a freed block at the top with room above it, a hole, the top chunk free,
almost full, full, a hole under a full top, all freed) malloc(getMaxAllocHeap()) works and one byte more fails: the
value is exact, not an estimate.

The flash's size measured on the chip (getFlashChipSize()) is case flash's flash.chip, which also writes there."""
import json
import pathlib
import secrets

import pytest
import sys
sys.path.insert(0, str(pathlib.Path(__file__).parent))   # bench_ready.py is staged beside the test (run_hardware.py)
import bench_ready  # noqa: E402


def settings(test_file):
    return json.loads(pathlib.Path(test_file).with_name("case.json").read_text())


def ask(dut, line, reply, timeout=10):
    dut.write(line)
    return dut.expect(reply + rb"\r?\n", timeout=timeout)


@pytest.fixture
def ready(dut):
    case = settings(__file__)
    nonce = secrets.token_hex(4)
    m = bench_ready.ready(dut, rb" (\S+)", nonce=nonce)
    assert m.group(1).decode() == case["build_id"], "the DUT runs another build"
    return case["target"]


def test_sizes(dut, ready, record_property):
    ram, chip, stack, free_stack, heap, free_heap, max_alloc = (
        int(x) for x in ask(dut, "sizes", rb"SIZES" + rb" (\d+)" * 7).groups())
    record_property("sizes", json.dumps(dict(ram=ram, ram_chip=chip, stack=stack, free_stack=free_stack, heap=heap,
                                             free_heap=free_heap, max_alloc=max_alloc)))
    assert chip % 1024 == 0 and chip >= ram > 0, f"getRamChipSize() {chip}, getRamSize() {ram}"
    assert 0 < free_stack < stack, f"getFreeStack() {free_stack} of {stack}"
    assert 0 < max_alloc <= free_heap <= heap, f"getMaxAllocHeap() {max_alloc}, getFreeHeap() {free_heap} of {heap}"
    n, first, taken, after, now = (int(x) for x in ask(dut, "min", rb"MIN" + rb" (\d+)" * 5).groups())
    record_property("min_free_heap", json.dumps(dict(n=n, first=first, taken=taken, after=after, free=now)))
    assert 0 < first <= heap, f"getMinFreeHeap() {first} of {heap}"
    assert n <= first - taken < n + 32, f"getMinFreeHeap() {first}, {taken} with {n} bytes taken"
    assert after == taken <= now, f"getMinFreeHeap() {taken} then {after}, getFreeHeap() {now} meanwhile"


def test_alloc(dut, ready, record_property):
    bad, states = (int(x) for x in ask(dut, "alloc", rb"ALLOC (\d+) (\d+)").groups())
    record_property("alloc", json.dumps(dict(wrong=bad, states=states)))
    assert states == 7
    assert bad == 0, f"getMaxAllocHeap() wrong in {bad} of {states} heap states"
