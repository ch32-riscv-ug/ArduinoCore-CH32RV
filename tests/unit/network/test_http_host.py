"""HTTPClient and WebServer (libraries/HTTPClient, libraries/WebServer) built
for the host on the Network library and run against Linux over a tap device,
as test_network_host.py does: the sketch (app_http.cpp) fetches from a Python
HTTP server through HTTPClient, and the driver (http_driver.py) talks to its
WebServer. Sanitizers on; skipped where user namespaces are not available.
"""
import importlib.util
import json
import pathlib
import subprocess
import sys

import pytest

HERE = pathlib.Path(__file__).resolve().parent
_spec = importlib.util.spec_from_file_location("network_host_build", HERE / "test_network_host.py")
_host = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(_host)
build = _host.build


@pytest.fixture(scope="module")
def sketch(tmp_path_factory):
    if subprocess.run(["unshare", "-rn", "true"], capture_output=True).returncode != 0:
        pytest.skip("unprivileged user namespaces are not available")
    return build(tmp_path_factory.mktemp("http-host"), HERE / "app_http.cpp", ("HTTPClient", "WebServer"))


def test_http_client_and_server(sketch):
    p = subprocess.run(["unshare", "-rn", sys.executable, "-I", str(HERE / "http_driver.py"), str(sketch)],
                       capture_output=True, text=True, timeout=600)
    assert p.returncode == 0, p.stderr
    results = json.loads(p.stdout.strip().splitlines()[-1])
    failed = {k: v for k, v in results.items() if isinstance(v, dict) and not v.get("ok")}
    assert not failed, json.dumps(failed, indent=1) + "\n" + "\n".join(results["sketch_output"])
    assert results["alive"], results["sketch_output"]
    reports = [l for l in results["sketch_output"] if "Sanitizer" in l or "runtime error" in l or "WATCHDOG" in l]
    assert not reports, results["sketch_output"]
