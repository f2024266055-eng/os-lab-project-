"""Capture the login and saved-trace screens from an isolated CI stack."""

import sys
from pathlib import Path

from playwright.sync_api import sync_playwright


def capture(base_url, output):
    output.mkdir(parents=True, exist_ok=True)
    with sync_playwright() as playwright:
        browser = playwright.chromium.launch()
        # The CI proxy uses Caddy's loopback certificate. The API smoke test
        # checks that certificate against the CI proxy's root separately.
        page = browser.new_page(
            viewport={"width": 1120, "height": 750}, ignore_https_errors=True
        )
        page.goto(base_url)
        page.get_by_role("button", name="Log in", exact=True).wait_for()
        page.get_by_role("button", name="Create an account").click()
        page.get_by_role("button", name="Back to log in").click()
        page.screenshot(path=output / "login.png")

        page.get_by_role("button", name="Create an account").click()
        page.get_by_label("Name", exact=True).fill("MemLab Demo")
        page.get_by_label("Email", exact=True).fill("preview@example.test")
        page.get_by_label("Password", exact=True).fill("local-ci-demo")
        page.get_by_role("button", name="Sign up", exact=True).click()
        page.get_by_text("You haven’t saved any traces yet.").wait_for()
        page.get_by_label("Title", exact=True).fill("Belady reference")
        page.get_by_label("Page references", exact=True).fill("1, 2, 3, 4, 1, 2, 5, 1, 2, 3, 4, 5")
        page.get_by_role("button", name="Save trace", exact=True).click()
        page.get_by_role("heading", name="Belady reference", exact=True).wait_for()
        page.screenshot(path=output / "saved-traces.png")

        page.get_by_role("link", name="Memory map", exact=True).click()
        page.get_by_role("button", name="Allocate", exact=True).click()
        page.get_by_text("Allocated 25 to P1.", exact=True).wait_for()
        page.screenshot(path=output / "allocation.png")
        page.get_by_role("button", name="Free", exact=True).click()
        page.get_by_text("Freed P1.", exact=True).wait_for()
        browser.close()


if __name__ == "__main__":
    capture(sys.argv[1], Path(sys.argv[2]))
