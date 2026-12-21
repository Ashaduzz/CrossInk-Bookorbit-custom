"""Set Up Wi-Fi from Phone: the reader's setup hotspot serves the phone page, lists the
networks it found, and joins and saves the one the phone sends. The simulator's Wi-Fi stub
joins (or fails) at once, and its hotspot answers on the scenario's local port, so each run
plays the phone with plain HTTP requests."""

from __future__ import annotations

import gzip
import json
import time
import urllib.error
import urllib.parse
import urllib.request

from server import load_seed
from sim import SimFs, file_transfer_portal, portal_request, sd_card

# NetworkMode::PHONE_WIFI_SETUP, File Transfer's network-boot payload.
PHONE_WIFI_SETUP_MODE = 10
# The simulator's scan: a strong secured network and a weaker open one.
NETWORKS = "Cottage:-48;Neighbour:-71:open"
STATUS_TIMEOUT_S = 15


def get_page(url: str) -> tuple[int, str]:
    """A page as a browser reads it: the reader serves its pages gzipped."""
    try:
        with urllib.request.urlopen(url + "/", timeout=5) as response:
            body = response.read()
            if response.headers.get("Content-Encoding") == "gzip":
                body = gzip.decompress(body)
            return response.status, body.decode()
    except urllib.error.HTTPError as error:
        return error.code, ""


class _NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, *args, **kwargs):
        return None


def redirect_of(url: str, host: str) -> tuple[int, str]:
    """A phone's sign-in check: the status and Location, without following them (the
    reader points at its port 80, which the simulator moves)."""
    request = urllib.request.Request(url, headers={"Host": host})
    try:
        with urllib.request.build_opener(_NoRedirect).open(request, timeout=5) as response:
            return response.status, response.headers.get("Location", "")
    except urllib.error.HTTPError as error:
        return error.code, error.headers.get("Location", "")


def post_join(url: str, ssid: str, password: str) -> tuple[int, str]:
    body = urllib.parse.urlencode({"ssid": ssid, "password": password}).encode()
    return portal_request("POST", url + "/join", body, {"Content-Type": "application/x-www-form-urlencoded"})


def wait_for_status(url: str, *wanted: str) -> dict:
    deadline = time.monotonic() + STATUS_TIMEOUT_S
    while True:
        code, body = portal_request("GET", url + "/status")
        assert code == 200, f"/status answered {code}: {body}"
        status = json.loads(body)
        if status["s"] in wanted:
            return status
        assert time.monotonic() < deadline, f"the join never finished: {status}"
        time.sleep(0.2)


def saved_ssids(fs: SimFs) -> list[str]:
    data = json.loads((fs.crosspoint / "wifi.json").read_text())
    return [network["ssid"] for network in data.get("credentials", [])]


def scenario_phone_wifi_setup_joins_and_saves() -> None:
    """The phone page and the network list load, a phone's sign-in check is sent to the page
    and its captive portal API names the page, a short password is refused, and a good one
    joins, saves the network as the last one joined, and hands File Transfer the connection."""
    manifest, _ = load_seed()
    with sd_card(manifest) as fs, file_transfer_portal(
            fs, mode=PHONE_WIFI_SETUP_MODE, extra_env={"CROSSPOINT_SIM_WIFI_NETWORKS": NETWORKS}) as url:
        code, page = get_page(url)
        assert code == 200 and "Wi-Fi for your reader" in page, "the setup page was not served"

        code, body = portal_request("GET", url + "/networks")
        networks = json.loads(body)
        assert [n["s"] for n in networks] == ["Cottage", "Neighbour"], f"network list: {networks}"
        assert networks[0]["o"] == 0 and networks[1]["o"] == 1, f"open flags: {networks}"

        # Apple's sign-in check: anything but its "Success" page opens the setup page.
        code, location = redirect_of(url + "/hotspot-detect.html", "captive.apple.com")
        assert code == 302 and location == "http://127.0.0.1/", f"the sign-in check was not redirected: {code} {location}"

        # Newer phones fetch the DHCP-announced address as the RFC 8908 captive portal API.
        code, body = portal_request("GET", url + "/", headers={"Accept": "application/captive+json"})
        api = json.loads(body)
        assert code == 200 and api == {"captive": True, "user-portal-url": "http://127.0.0.1/"}, \
            f"captive portal API: {code} {body}"

        code, body = post_join(url, "Cottage", "short")
        assert code == 400, f"a 5-character password was accepted: {code} {body}"
        assert wait_for_status(url, "waiting")["n"] == "", "a refused request started a join"

        code, body = post_join(url, "Cottage", "correct horse")
        assert code == 200, f"join refused: {code} {body}"
        status = wait_for_status(url, "ok", "failed")
        assert status == {"s": "ok", "n": "Cottage"}, f"join result: {status}"

        # The setup screen hands over and File Transfer serves its own page on the network.
        deadline = time.monotonic() + STATUS_TIMEOUT_S
        while True:
            try:
                code, page = get_page(url)
            except OSError:
                code, page = 0, ""
            if code == 200 and "Wi-Fi for your reader" not in page:
                break
            assert time.monotonic() < deadline, "File Transfer never started after the join"
            time.sleep(0.2)
        assert "Little Library" in page, "File Transfer's page is not the portal"

        data = json.loads((fs.crosspoint / "wifi.json").read_text())
        assert "Cottage" in saved_ssids(fs), f"Cottage was not saved: {data}"
        assert data.get("lastConnectedSsid") == "Cottage", f"last network joined: {data}"


def scenario_phone_wifi_setup_reports_failed_join() -> None:
    """A network the reader can't join is reported to the phone, saves nothing, and leaves
    the setup page up for another try."""
    manifest, _ = load_seed()
    with sd_card(manifest) as fs, file_transfer_portal(
            fs, mode=PHONE_WIFI_SETUP_MODE,
            extra_env={"CROSSPOINT_SIM_WIFI_NETWORKS": NETWORKS, "CROSSPOINT_SIM_WIFI_CONNECT": "fail"}) as url:
        code, body = post_join(url, "Cottage", "wrong password")
        assert code == 200, f"join refused: {code} {body}"
        status = wait_for_status(url, "ok", "failed")
        assert status == {"s": "failed", "n": "Cottage", "why": "refused"}, f"join result: {status}"
        assert "Cottage" not in saved_ssids(fs), "a failed network was saved"

        code, page = get_page(url)
        assert code == 200 and "Wi-Fi for your reader" in page, "the setup page went away after a failed join"
