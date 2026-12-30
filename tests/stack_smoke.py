"""Exercise sessions, trace persistence, ownership, and the replacement API."""

import json
import sys
import uuid
from http.cookiejar import CookieJar
from urllib.error import HTTPError
from urllib.request import HTTPCookieProcessor, Request, build_opener


def run(base_url):
    first = build_opener(HTTPCookieProcessor(CookieJar()))
    second = build_opener(HTTPCookieProcessor(CookieJar()))

    def call(client, method, path, expected, data=None):
        request = Request(
            f"{base_url}/api{path}",
            method=method,
            data=json.dumps(data).encode() if data is not None else None,
            headers={"Content-Type": "application/json"} if data is not None else {},
        )
        try:
            response = client.open(request, timeout=10)
        except HTTPError as exc:
            response = exc
        with response:
            raw = response.read()
            assert response.status == expected, (method, path, expected, response.status, raw)
            return json.loads(raw) if raw else None

    call(first, "GET", "/health", 200)
    allocation = call(first, "POST", "/simulate/allocation", 200, {
        "total_memory": 32, "policy": "first_fit",
        "operations": [{"type": "alloc", "pid": "A", "size": 12}],
    })
    assert allocation["blocks"][0]["pid"] == "A" and allocation["stats"]["free"] == 20
    paging = call(first, "POST", "/simulate/paging", 200, {
        "page_size": 4, "frame_count": 2, "addresses": [1, 3, 6],
    })
    assert paging["summary"]["tlb_hits"] == 1 and paging["steps"][2]["physical_address"] == 6
    call(first, "GET", "/traces", 401)
    call(first, "GET", "/auth/session", 401)
    suffix = uuid.uuid4().hex[:12]
    account = {"name": f"Smoke {suffix}", "email": f"{suffix}@example.test", "password": suffix}
    user = call(first, "POST", "/auth/register", 201, account)["user"]
    call(second, "POST", "/auth/register", 409, account)
    assert call(first, "GET", "/auth/session", 200)["user"] == user
    assert call(first, "GET", "/traces", 200)["traces"] == []

    pages = [1, 2, 3, 4, 1, 2, 5, 1, 2, 3, 4, 5]
    trace = call(first, "POST", "/traces", 201, {"title": "Belady", "reference_string": pages})
    trace_path = f"/traces/{trace['id']}"
    call(first, "POST", "/auth/logout", 204, {})
    call(first, "GET", "/auth/session", 401)
    call(first, "POST", "/auth/login", 401, {**account, "password": "incorrect"})
    call(first, "POST", "/auth/login", 200, account)
    assert call(first, "GET", "/traces", 200)["traces"][0]["id"] == trace["id"]
    assert call(first, "PATCH", trace_path, 200, {"title": "FIFO demo"})["title"] == "FIFO demo"

    other = {"name": f"Other {suffix}", "email": f"other-{suffix}@example.test", "password": suffix}
    call(second, "POST", "/auth/register", 201, other)
    assert call(second, "GET", f"/traces?user_id={user['id']}", 200)["traces"] == []
    call(second, "GET", trace_path, 404)
    call(second, "PATCH", trace_path, 404, {"title": "Other account"})
    call(second, "DELETE", trace_path, 404)

    simulation = {"algorithm": "FIFO", "frame_count": 3, "reference_string": pages}
    saved = call(first, "POST", "/simulate/replacement", 200, {**simulation, "trace_id": trace["id"]})
    assert saved["page_faults"] == 9 and saved["page_hits"] == 3
    assert len(saved["snapshots"]) == len(pages)
    assert call(first, "GET", "/simulations", 200)["simulations"][0]["id"] == saved["run_id"]
    assert call(second, "GET", "/simulations", 200)["simulations"] == []
    anonymous = build_opener()
    call(anonymous, "POST", "/simulate/replacement", 401, simulation)
    result = call(anonymous, "POST", "/simulate/replacement", 200,
                  {**simulation, "frame_count": 4, "save_run": False})
    assert result["page_faults"] == 10 and "run_id" not in result
    for measurement in (saved, result):
        print(f"FIFO, {measurement['frame_count']} frames: "
              f"{measurement['page_faults']} faults, {measurement['page_hits']} hits")
    call(first, "DELETE", trace_path, 200)
    call(first, "GET", trace_path, 404)
    print("Stack smoke test passed")


if __name__ == "__main__":
    run(sys.argv[1].rstrip("/") if len(sys.argv) > 1 else "http://127.0.0.1:8080")
