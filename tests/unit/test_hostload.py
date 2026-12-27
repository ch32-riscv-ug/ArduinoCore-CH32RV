from harness import hostload


def test_cpu_times_leave_guest_time_out():
    assert hostload.cpu_times("cpu  10 1 5 100 4 0 2 0 7 0\ncpu0 1 1 1 1\n") == (104, 122)


def test_facts_give_the_average_and_the_busiest_window():
    load = hostload.IdleCpu()
    idle = total = 0
    load.samples = [(0, 0)]
    for second in range(40):
        total += 400
        idle += 0 if 10 <= second < 22 else 200
        load.samples.append((idle, total))
    assert load.facts() == dict(average=35.0, busiest_10s=0.0)


def test_facts_of_a_short_case_and_of_none():
    load = hostload.IdleCpu()
    assert load.facts() == {}
    load.samples = [(0, 0), (100, 400)]
    assert load.facts() == dict(average=25.0, busiest_10s=25.0)


def test_no_proc_stat(monkeypatch):
    monkeypatch.setattr(hostload, "STAT", "/nonexistent/stat")
    with hostload.IdleCpu() as load:
        pass
    assert load.facts() == {}
