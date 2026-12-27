"""How much of the PC's CPU was idle while a case ran. A PC with none left reads a console, a capture or a socket late:
a DUT that talks through the debug mailbox drops what nobody takes within 100 ms, so a case can fail with nothing wrong
in the DUT, the core or the tools. The figures tell such a failure from one worth looking into."""
import threading

STAT = "/proc/stat"


def cpu_times(text):
    """(idle, total) ticks of all the CPUs, from /proc/stat's text."""
    ticks = [int(v) for v in text.split("\n", 1)[0].split()[1:9]]      # guest time is in user time already
    return ticks[3] + ticks[4], sum(ticks)                             # idle + iowait


def idle_percent(first, last):
    total = last[1] - first[1]
    return round(100 * (last[0] - first[0]) / total, 1) if total > 0 else None


class IdleCpu:
    """with IdleCpu() as load: ...; load.facts() -> {"average": 41.0, "busiest_10s": 0.3}, {} where there is no
    /proc/stat (macOS, Windows)."""
    WINDOW = 10

    def __init__(self):
        self.samples, self.done, self.thread = [], threading.Event(), None

    def _sample(self):
        try:
            with open(STAT) as f:
                self.samples.append(cpu_times(f.read()))
            return True
        except OSError:
            return False

    def _run(self):
        while not self.done.wait(1):
            self._sample()

    def __enter__(self):
        if self._sample():
            self.thread = threading.Thread(target=self._run, daemon=True)
            self.thread.start()
        return self

    def __exit__(self, *_):
        self.done.set()
        if self.thread:
            self.thread.join()
            self._sample()

    def facts(self):
        s = self.samples
        if len(s) < 2 or idle_percent(s[0], s[-1]) is None:
            return {}
        step = min(self.WINDOW, len(s) - 1)
        windows = [p for a, b in zip(s, s[step:]) if (p := idle_percent(a, b)) is not None]
        return dict(average=idle_percent(s[0], s[-1]), busiest_10s=min(windows))
