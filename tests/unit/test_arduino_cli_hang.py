"""tools/index/arduino_cli_hang.py: which hangs are arduino-cli's own."""
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[2] / "tools/index"))
from arduino_cli_hang import only_own_deadlock, own_deadlock  # noqa: E402

WATCH = ("goroutine 66 gp=0x1 m=nil [chan send]:\nruntime.gopark(...)\n"
         "github.com/arduino/arduino-cli/x/discoverymanager.(*DiscoveryManager).Watch.func2()\n\n"
         "goroutine 5 [IO wait]:\n")
STOPPED = "E           pytest_embedded_arduino_cli.upload_process.UploadTimeoutError: arduino-cli upload printed nothing\n"
QUIT = "SIGQUIT: quit\nPC=0x1\n\n"


def test_the_deadlock_is_told_from_a_tool_that_hangs():
    assert own_deadlock(WATCH)
    assert not own_deadlock(WATCH.replace("[chan send]", "[IO wait]"))
    assert not own_deadlock("goroutine 1 [chan send]:\nmain.main()\n\n" + WATCH.replace("chan send", "select"))


def test_a_case_runs_again_only_when_nothing_else_failed():
    log = QUIT + WATCH + STOPPED
    assert only_own_deadlock(log) and only_own_deadlock(log + log)
    assert not only_own_deadlock(log + "E       AssertionError: 3 != 4\n")
    assert not only_own_deadlock(log + QUIT + WATCH.replace("chan send", "IO wait") + STOPPED)
    assert not only_own_deadlock(STOPPED)
    assert not only_own_deadlock(QUIT + WATCH)
