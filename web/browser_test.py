"""Offline checks for the packaged HTMLs. Requires Playwright with Chromium."""
from pathlib import Path
import json
import shutil
from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parent.parent
with sync_playwright() as pw:
    browser = pw.chromium.launch(executable_path=shutil.which("chromium"), headless=True)
    for lang in ("hu", "en"):
        page = browser.new_page(viewport={"width": 1380, "height": 900}, offline=True)
        page.set_default_timeout(60000)
        errors = []
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.set_content((root/"doc"/f"OpActivator.{lang}.html").read_text(encoding="utf-8"))

        def wait():
            page.wait_for_function("!!session?.stats && !waiting.size && !executing")
            assert page.evaluate("!session.stats.missing && !session.stats.errors"), page.evaluate("session.stats")

        def upload(name, obj):
            page.locator("#arcFile").set_input_files({
                "name": name + ".json", "mimeType": "application/json",
                "buffer": json.dumps(obj).encode()})

        wait()
        page.click("#step")
        wait()
        assert page.evaluate("runtime.count===1 && !runtime.done")
        page.click("#fast")
        wait()
        assert page.evaluate("target(g,current(),'value').num===1")
        page.click("#browse")
        page.click("#verify")
        page.wait_for_function('document.querySelector("#stability").textContent.includes("✓")')
        page.select_option("#scope", "orphan")
        assert page.locator("[data-list]").count()
        page.click("#cancel")
        page.click("#quickRecursion")
        page.click("#nextCall")
        wait()
        page.click("#language")
        assert page.evaluate("document.documentElement.lang") != lang
        assert page.locator(".frameCard").count()==2
        page.click("#fast")
        wait()
        assert page.inner_text("#outcome")=="= 120"
        page.click("#runTests")
        page.wait_for_selector(".checks")
        assert page.locator(".checks .good").count()==17
        page.click("#cancel")
        print(lang, "PASS Get, snapshot stability, frames, recursion, language switch", flush=True)
        if lang == "hu":
            page.click("#arcOpen")
            task = {"train":[{"input":[[1,2,3]],"output":[[3,2,1]]}],
                    "test":[{"input":[[1],[2]]},{"input":[[1]]}]}
            upload("solutions", {"a":[[[2],[1]],[[2]]]})
            upload("challenges", {"a":task,"b":task})
            page.wait_for_selector("details.testOutput")
            page.locator("details.testOutput summary").first.click()
            assert page.locator("details.testOutput[open] .pixels button").count()==2
            page.select_option("#taskSelect","b")
            page.wait_for_selector(".gridEmpty")
            assert page.locator(".gridEmpty").count()==2
            btn=page.locator(".pixels button").first
            pixel_id=btn.get_attribute("data-jump")
            btn.click()
            page.wait_for_selector(".swatch")
            assert "#"+pixel_id in page.inner_text("#cellDetail")
            assert "right" in page.inner_text("#cellDetail")
            page.click("#cancel")
            page.click("#arcOpen")
            upload("invalid", {"train":[{"input":[[30]]}],"test":[{"input":[[0]]}]})
            page.wait_for_function('document.querySelector("#arcMsg").textContent.includes("Invalid grid")')
            grid=[[x%10 for x in range(30)] for _ in range(30)]
            pair={"input":grid,"output":grid}
            upload("single",{"train":[pair],"test":[pair]})
            page.wait_for_selector("details.testOutput")
            wait()
            assert page.locator(".pixels button").count()==3600
            print("PASS ARC-AGI · 4 × 30 × 30",page.evaluate("[session.stats,session.read]"),flush=True)
        assert not errors,errors
        page.close()
    browser.close()
