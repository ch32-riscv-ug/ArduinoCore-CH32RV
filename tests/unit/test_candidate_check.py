"""tools/index/candidate_check.py: what it decides before and after a board is touched."""
import json
import pathlib
import subprocess
import sys
import tarfile
import zipfile

import pytest

REPO = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "tools/index"))

import candidate_check                      # noqa: E402
import install_check                        # noqa: E402

BOARDS = (REPO / "boards.txt").read_text(encoding="utf-8")


def bench(tmp_path, *boards):
    path = tmp_path / "bench.toml"
    path.write_text('gdb = "/x/gdb"\n' + "".join(
        f'[[board]]\nname = "{n}"\naddress = "{a}"\nexpect = "{e}"\n' for n, a, e in boards))
    return path


def test_the_board_menu_follows_from_the_part_or_the_series(tmp_path):
    got = candidate_check.targets(bench(
        tmp_path, ("a", "oep://e8f60ae84e28/v203c8t6", "CH32V203C8T6"), ("b", "wchlink://38EF8F06BDC2", "CH32V307"),
        ("c", "wchlink://A94B8F062EE9", "CH32H417QEU6")), BOARDS)
    assert [(t["name"], t["fqbn"].split(":", 2)[2]) for t in got] == [
        ("a", "CH32V203:part=CH32V203C8T6"), ("b", "CH32V307:part=ANY"),
        ("c-v3f", "CH32H417:part=CH32H417QEU6,core=v3f"), ("c-v5f", "CH32H417:part=CH32H417QEU6,core=v5f")]


@pytest.mark.parametrize("address, expect", [("COM3", "CH32V203"), ("wchlink://38EF8F06BDC2", "CH32Z999")])
def test_a_bench_file_that_cannot_be_meant_is_refused(tmp_path, address, expect):
    with pytest.raises(ValueError):
        candidate_check.targets(bench(tmp_path, ("a", address, expect)), BOARDS)


def test_a_board_can_be_spared_a_case_and_a_misspelt_one_is_refused(tmp_path):
    path = bench(tmp_path, ("a", "wchlink://A94B8F062EE9", "CH32V203"), ("b", "wchlink://38EF8F06BDC2", "CH32V307"))
    text = path.read_text()
    path.write_text(text + '[core.a]\nskip = { erase-all = "why" }\n')
    assert [t["skip"] for t in candidate_check.targets(path, BOARDS)] == [{"erase-all": "why"}, {}]
    for table in ('[core.x]\nskip = { erase-all = "why" }\n', '[core.a]\nskip = { erase = "why" }\n'):
        path.write_text(text + table)
        with pytest.raises(ValueError):
            candidate_check.targets(path, BOARDS)


@pytest.mark.parametrize("chip, watched", [
    ("CH32V203", "Could not insert hardware watchpoint 7.\nAT unwatched x=1\n"),
    ("CH32H417", "AT watch turns=1\nAT watch turns=2\n")])
def test_a_stop_the_debugger_missed_is_a_failure(chip, watched):
    class Board:
        series = chip
    text = "AT setup\nAT loop turns=0\nAT next turns=1\nAT twice x=1\nAT again turns=1\nAT hardware x=1\n" + watched
    candidate_check.gdb_result(Board, text)
    for line in text.splitlines():
        with pytest.raises(install_check.Failure):
            candidate_check.gdb_result(Board, text.replace(line, ""))


@pytest.mark.parametrize("host, name", [("x86_64-pc-linux-gnu", "ch32rv"), ("x86_64-mingw32", "ch32rv.exe")])
def test_an_unreleased_ch32rv_is_packed_as_a_release_is(tmp_path, monkeypatch, host, name):
    monkeypatch.setattr(install_check, "host_key", lambda: host)
    monkeypatch.setattr(install_check.subprocess, "run",
                        lambda *a, **k: subprocess.CompletedProcess(a, 0, "ch32rv 1.2.3\n", ""))
    www = tmp_path / "www"
    www.mkdir()
    binary = tmp_path / "built"
    binary.write_bytes(b"the tool")
    fragment = json.loads(install_check.pack_ch32rv(binary, www).read_text())
    digest = install_check.sha256(binary)[:8]
    assert fragment["version"] == f"1.2.3-candidate.{digest}"
    system, = fragment["systems"]
    archive = www / system["archiveFileName"]
    assert system["host"] == host and system["checksum"] == f"SHA-256:{install_check.sha256(archive)}"
    if archive.suffix == ".zip":
        names = zipfile.ZipFile(archive).namelist()
    else:
        with tarfile.open(archive) as tar:
            member, = tar.getmembers()
            assert member.mode & 0o111
            names = [member.name]
    assert names == [f"ch32rv-1.2.3-candidate.{digest}-{host}/{name}"]


def test_arduino_clis_own_deadlock_is_told_from_a_tool_that_hangs():
    watch = ("goroutine 66 gp=0x1 m=nil [chan send]:\nruntime.gopark(...)\n"
             "github.com/arduino/arduino-cli/x/discoverymanager.(*DiscoveryManager).Watch.func2()\n\ngoroutine 5 [IO wait]:\n")
    assert "own deadlock" in candidate_check.own_deadlock(watch)
    assert candidate_check.own_deadlock(watch.replace("[chan send]", "[IO wait]")) == ""
    assert candidate_check.own_deadlock("goroutine 1 [chan send]:\nmain.main()\n\n" + watch.replace("chan send", "select")) == ""
