"""Capture and assert research dashboard states through the actual loopback APIs."""
import argparse
import hashlib
import json
from pathlib import Path
import socket
import subprocess
import sys
import time
from urllib.error import URLError
from urllib.request import urlopen

from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parents[1]


def free_port():
    with socket.socket() as sock:
        sock.bind(("127.0.0.1",0))
        return sock.getsockname()[1]


def open_fixture(browser,tool,options):
    port = free_port()
    url = f"http://127.0.0.1:{port}"
    process = subprocess.Popen(
        [sys.executable,str(ROOT/"tools"/tool),"--port",str(port),"--paused",*options],
        cwd=ROOT,
    )
    try:
        for _ in range(100):
            try:
                with urlopen(url+"/api/latest",timeout=1) as response:
                    initial = json.load(response)["t"]
                break
            except URLError:
                if process.poll() is not None:
                    raise RuntimeError(f"{tool} exited before serving")
                time.sleep(0.05)
        else:
            raise RuntimeError(f"{tool} did not start")
        page = browser.new_page(base_url=url,viewport={"width":1320,"height":1000},device_scale_factor=2)
        errors = []
        page.on("pageerror", lambda error: errors.append(str(error)))
        page.goto(url)
        page.wait_for_function("t => a.last?.t === t && online",arg=initial)
        return process,page,initial,errors
    except BaseException:
        process.terminate()
        process.wait()
        raise


def advance(page,position,target):
    while position<target-0.000001:
        step = min(18,target-position)
        response = page.request.post("/api/playback",data=f"{step:.6f}")
        assert response.ok,response.text()
        position = response.json()["position"]
        latest = page.request.get("/api/latest").json()["t"]
        page.wait_for_function("t => online && a.last?.t >= t",arg=latest)
    return position


def capture(page,out,stem,canvas):
    if out is None:
        return
    page.evaluate("() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve)))")
    page.screenshot(path=out/f"{stem}.png",full_page=True,animations="disabled")
    panel = page.locator(f"#{canvas}").locator("xpath=ancestor::section[1]")
    assert "SIMULATED" in panel.locator("h2").get_attribute("data-provenance")
    if canvas=="exposure":
        loading = page.locator("#fast").locator("xpath=ancestor::section[1]")
        page.evaluate("window.scrollTo(0, 0)")
        first,last = loading.bounding_box(),panel.bounding_box()
        page.screenshot(path=out/f"{stem}-panel.png",animations="disabled",full_page=True,
                        clip={"x":first["x"],"y":first["y"],"width":first["width"],
                              "height":last["y"]+last["height"]-first["y"]})
    else:
        panel.screenshot(path=out/f"{stem}-panel.png",animations="disabled")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out",type=Path,default=ROOT/"docs/images/dashboard")
    parser.add_argument("--check",action="store_true",help="assert states without writing images")
    parser.add_argument("--synthetic-only",action="store_true",help="Skip private recording replay")
    args = parser.parse_args()
    out = None if args.check else args.out
    if out:
        out.mkdir(parents=True,exist_ok=True)
    manifest = {"analytics":"3.0-research","seed":4781,"scenario":"trial","pixelRatio":2,
                "viewport":[1320,1000],"script":"tools/capture_dashboard.py","states":{}}
    with sync_playwright() as playwright:
        browser = playwright.chromium.launch()
        process,page,pos,errors = open_fixture(browser,"mock_server.py",["--seed","4781"])
        try:
            assert "SIMULATED DATA" in page.locator("#sim").inner_text()
            for target,stem,canvas in [
                (350,"01-forecast-simulated","moisture"),
                (452,"02-combined-exposure-simulated","exposure"),
                (611,"03-recovery-simulated","recovery"),
            ]:
                pos = advance(page,pos,target)
                state = page.evaluate("""() => ({
                  t:a.last.t,baseline:a.segment?.baseline,forecast:visibleForecast('M'),
                  severity:document.querySelector('#severity').textContent,
                  total:a.totals(),cycles:a.segment?.cycles,recovery:a.segment?.recovery})""")
                assert state["baseline"]["t"]==150,state
                if target==350:
                    assert 20<state["forecast"]["eta"]<50,state
                elif target==452:
                    assert state["severity"]=="Elevated combined exposure" and state["cycles"]["wet"]>0,state
                    assert state["total"]["D"]>0,state
                else:
                    assert state["total"]["restD"]>0,state
                    assert all(ch.get("half") is not None for ch in state["recovery"]["channels"].values()),state
                capture(page,out,stem,canvas)
                manifest["states"][stem] = state
            assert not errors,errors
        finally:
            page.close()
            process.terminate()
            process.wait()

        if not args.synthetic_only:
            process,page,pos,errors = open_fixture(browser,"replay_server.py",[])
            try:
                assert "RECORDED REPLAY" in page.locator("#sim").inner_text()
                assert page.locator("#excOn").is_disabled() and page.locator("#tare").is_disabled()
                assert page.request.put("/api/excitation",data="on").status==409
                assert page.request.post("/api/playback",data="1",headers={"Origin":"https://invalid.example"}).status==403
                pos = advance(page,pos,260)
                assert "baseline at 243.3 s" in page.locator("#historicalEvents").text_content()
                assert page.evaluate("a.segment === null && a.cycles.count === 0")
                assert not errors,errors
                page.locator("#historical summary").click()
                if out:
                    page.screenshot(path=out/"04-recorded-replay.png",full_page=True,animations="disabled")
            finally:
                page.close()
                process.terminate()
                process.wait()
        manifest["chromium"] = browser.version
        browser.close()
    manifest["inputSha256"] = {
        name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in (
            "web/index.html","tools/mock_server.py","tools/replay_server.py",
            "tools/playback.py",*([] if args.synthetic_only else ["data/bench/session-v2.0.csv"]))
    }
    manifest["baseCommit"] = subprocess.check_output(["git","rev-parse","main"],cwd=ROOT,text=True).strip() if out else None
    if out:
        manifest["images"] = {p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(out.glob("*.png"))}
        (out/"manifest.json").write_text(json.dumps(manifest,indent=2)+"\n",encoding="utf-8")
    print("Mock forecast, combined exposure and recovery checks passed.")
    if not args.synthetic_only:
        print("Private read-only replay checks passed.")


if __name__ == "__main__":
    main()
