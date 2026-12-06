"""The BookOrbit Home widgets added by Little Library: offered on the web portal's Home
Screen tab with their names, drawn in its preview and on the reader, and opening what they
promise."""

from __future__ import annotations

import json
import urllib.request

from server import load_seed
from sim import UI_THEME_BOOKORBIT, file_transfer_portal, run_simulator, sd_card

from .home import HOME_LAYOUT_MOSAIC, HOME_TEMPLATE, post_home_pages, read_home_page_entries

# BookOrbitHomePages::Widget, appended after the twenty upstream ones.
NEW_WIDGETS = {"today": 20, "battery": 21, "update_ready": 22, "shortcuts": 23, "battery_use": 24}
NEW_WIDGET_NAMES = {20: "Today", 21: "Battery", 22: "Updates", 23: "Shortcuts", 24: "Battery Use"}


def scenario_home_device_widgets() -> None:
    """Today, Battery, Updates, Shortcuts and Battery use: the portal lists them by name,
    previews a Home page made of them and saves it; the reader then draws that page, and
    Confirm on its first tile, Battery, opens Battery Use."""
    manifest, _ = load_seed()
    with sd_card(manifest) as fs:
        fs.write_settings(uiTheme=UI_THEME_BOOKORBIT)
        slots = [NEW_WIDGETS[name] for name in ("battery", "today", "shortcuts", "battery_use", "update_ready")]
        home = {"template": HOME_TEMPLATE["home"], "custom": True, "layout": HOME_LAYOUT_MOSAIC,
                "slots": [{"w": widget} for widget in slots]}
        body = {"pages": [home, {"template": HOME_TEMPLATE["library"], "custom": False},
                          {"template": HOME_TEMPLATE["stats"], "custom": False}], "layouts": []}
        with file_transfer_portal(fs) as url:
            with urllib.request.urlopen(url + "/api/home-pages", timeout=20) as response:
                offered = {w["id"]: w["name"] for w in json.load(response)["widgets"]}
            for widget, name in NEW_WIDGET_NAMES.items():
                assert offered.get(widget) == name, (widget, offered.get(widget))
            status, kind, image = post_home_pages(url, body, "/api/home-pages/preview?page=0")
            assert (status, kind) == (200, "image/bmp") and image[:2] == b"BM", (status, kind)
            status, _, reason = post_home_pages(url, body)
            assert status == 200, (status, reason)

        saved = read_home_page_entries(fs)[0]
        assert saved["flags"] == 1 and [w for w, _ in saved["slots"]][:len(slots)] == slots, saved

        output = run_simulator(fs, input_script="3000:CONFIRM:120;6000:QUIT", choice="none", timeout_s=20)
        assert "Ignoring unreadable Home pages" not in output, "Home did not read the saved page"
        assert "Battery Use: asleep" in output, "Confirm on the Battery tile did not open Battery Use"
