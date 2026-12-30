"""arduino-cli 1.5.1's own deadlock, told from its goroutines (a Go program prints them on SIGQUIT).

en: Its port watcher hands out the ports known so far with a lock held, to a reader that has left because it found its
port; the end of the upload then waits for that lock for ever. It takes a PC with more than ten ports. The upload
itself is over by then, so running the board again is right.
ja: ポートの監視が、それまでに分かったポートを、ロックを持ったまま渡す。受け手が目的のポートを見つけて先に抜けていると、
送る側が止まり、書き込みの終わりがそのロックを待ち続ける。ポートが 10 個を超える PC で起きる。書き込みは済んでいる。
"""
import re


def own_deadlock(text):
    """Whether these goroutines show it."""
    return bool(re.search(r"\[chan send[^\n]*\n(?:(?!\ngoroutine ).)*DiscoveryManager\)\.Watch\.func2", text, re.S))


def only_own_deadlock(log):
    """Whether nothing but this deadlock failed in a pytest log: each upload stopped shows it, and no other error."""
    dumps = log.split("SIGQUIT: quit\n")[1:]
    errors = re.findall(r"^E {3,}((?:\w+\.)*\w*(?:Error|Exception|Failed|Timeout))\b", log, re.M)
    return bool(dumps and errors) and all(map(own_deadlock, dumps)) and all(
        e.endswith("UploadTimeoutError") for e in errors)
