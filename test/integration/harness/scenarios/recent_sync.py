"""Reading positions nobody syncs by hand: the recent books behind the sleep screen, and a
book opened while Wi-Fi at Home is up. The newest save of a position wins: the server's
timestamp against the time this device last moved it (saved_at.bin)."""

from __future__ import annotations

import random
import re
import time
import zipfile
from pathlib import Path

from formats import local_highlight, read_progress_bin, write_progress_bin, write_stats_queue
from server import (BASE_URL, FRESH_BOOK, annotation_adds, load_seed, peer_device, server_with_failing_progress,
                    verify_device)
from sim import LIBRARY, SIM_DEVICE_ID, SimFs, needs, sd_card, sleep_sync

from .home import home_snapshot_header
from .home_wifi import HOME_WIFI_SIM_ENVS, booted, wait_for_page

# The profiles built with CROSSINK_APP_SYNC_RECENT_BOOKS (!FREEINK_MCU_C3).
RECENT_SYNC_SIM_ENVS = HOME_WIFI_SIM_ENVS
# The profile with Sync While Asleep and Last Sleep Sync (CROSSINK_APP_SLEEP_SYNC_REPEAT).
SLEEP_REPEAT_SIM_ENVS = ("x4-classic-simulator",)
# LastSleepSync::Outcome
SYNC_DONE, SYNC_NO_WIFI, SYNC_SERVER_FAILED = 1, 2, 3


def place_book(fs: SimFs, book: dict, progress: tuple[int, int, int]) -> str:
    """A library book on the card under /books at `progress`, not the open one."""
    sim_path = f"/books/{Path(book['file']).name}"
    fs.place(LIBRARY / book["file"], sim_path)
    write_progress_bin(fs.progress_file(sim_path), *progress)
    return sim_path


@needs(*RECENT_SYNC_SIM_ENVS)
def scenario_sleep_sync_recent_books() -> None:
    """Behind the sleep screen, each recent book goes the way of its newest save: one that
    another reader saved since this device last moved it takes the server's position, one
    this device moved since the server's save sends its own. Neither was ever synced."""
    manifest, _ = load_seed()
    open_book, pulled, pushed = manifest["progress"][7], manifest["progress"][8], manifest["progress"][9]
    peer = peer_device(manifest)
    now = int(time.time())
    peer.put_progress(pulled["hash"], "/body/DocFragment[5]/body/p[1]/text().0", 0.9, timestamp=now)
    # Dated now: the server keeps the newest save, and an earlier run left the device's there.
    peer.put_progress(pushed["hash"], "/body/DocFragment[1]/body/p[1]/text().0", 0.05, timestamp=now)

    with sd_card(manifest) as fs:
        fs.enable_sync_on_sleep()
        open_path = fs.open_book(open_book, progress=(1, 0, 1))
        pulled_path = place_book(fs, pulled, (0, 0, 1))
        fs.write_save_time(pulled["hash"], now - 7200)
        pushed_path = place_book(fs, pushed, (4, 0, 1))
        # Ahead of the server's save whatever date the server gives it.
        fs.write_save_time(pushed["hash"], now + 600)
        fs.write_recent_books([open_path, pulled_path, pushed_path])

        output = sleep_sync(fs)
        assert "Recent books: syncing 2 positions" in output, "the sleep sync skipped the recent books"
        assert f"Recent book {pulled_path}: took the server's newer position" in output, \
            "the newer server save did not come down"
        assert f"Recent book {pushed_path}: sent this device's newer position" in output, \
            "the newer local save did not go up"
        # The device scan then files the books where the catalog puts them, state and all.
        moved = dict(re.findall(r"Moved (\S+) -> (.+)", output))
        progress = read_progress_bin(fs.progress_file(moved.get(pulled_path, pulled_path).strip()))
        assert progress and progress["spine"] == 4, f"the pulled book is not where the server is: {progress}"
        assert fs.read_save_time(pulled["hash"]) == int(peer.get_progress(pulled["hash"])["timestamp"]), \
            "the pulled position did not take the server's date as its save time"

    remote = peer.get_progress(pushed["hash"])
    assert remote.get("device_id") == SIM_DEVICE_ID, f"the device's position was not uploaded: {remote}"
    assert float(remote.get("percentage", 0)) > 0.5, f"server progress not advanced: {remote}"


@needs(*RECENT_SYNC_SIM_ENVS)
def scenario_sleep_sync_without_open_book() -> None:
    """With no book open, the sleep sync still runs under the BookOrbit theme: the recent
    books' positions, then the Home snapshot."""
    manifest, _ = load_seed()
    pulled = manifest["progress"][8]
    peer = peer_device(manifest)
    peer.put_progress(pulled["hash"], "/body/DocFragment[5]/body/p[1]/text().0", 0.9, timestamp=int(time.time()))

    with sd_card(manifest) as fs:
        fs.enable_sync_on_sleep()
        pulled_path = place_book(fs, pulled, (0, 0, 1))
        fs.write_recent_books([pulled_path])

        output = sleep_sync(fs)
        assert "Restarting into the BookOrbit sleep sync" in output, "no book open: sleep did not sync"
        assert f"Recent book {pulled_path}: took the server's newer position" in output, \
            "the recent book was not synced"
        assert home_snapshot_header(fs) is not None, "the Home snapshot was not refreshed"
        assert output.index("Recent book ") < output.rindex("Sleep sync over"), "the order is off"


@needs(*RECENT_SYNC_SIM_ENVS)
def scenario_sleep_sync_recent_book_reading_data() -> None:
    """A book read here, then put down for another before the device slept: the sleep sync
    sends its reading time and its highlights too, before its position."""
    manifest, books = load_seed()
    book = books[FRESH_BOOK["recent_reading_data"]]
    now = int(time.time())
    text = f"Recent book highlight {now}"

    with sd_card(manifest) as fs:
        fs.enable_sync_on_sleep()
        open_path = fs.open_book(manifest["progress"][7], progress=(1, 0, 1))
        recent_path = place_book(fs, book, (2, 0, 1))
        fs.write_save_time(book["hash"], now + 600)
        fs.write_local_highlights(book, recent_path, [local_highlight(text, 4242, now)])
        write_stats_queue(fs.stats_queue(book["hash"]), now - 600, 5)
        fs.write_recent_books([open_path, recent_path])

        output = sleep_sync(fs)
        assert f"Recent book {recent_path}: sent 5 reading events, 1 highlights" in output, \
            "the recent book's reading time and highlight did not go up"
        assert output.index(f"Recent book {recent_path}: sent 5") < \
            output.index(f"Recent book {recent_path}: sent this device's newer position"), \
            "the position went up before the reading time"
        assert not fs.stats_queue(book["hash"]).exists(), "the sent reading time stayed queued"

    texts = [a["text"] for a in annotation_adds(verify_device(manifest, "recentdata"), book["hash"])]
    assert text in texts, f"the highlight is not on the server: {texts}"


@needs(*RECENT_SYNC_SIM_ENVS)
def scenario_sleep_sync_reading_first() -> None:
    """What was read goes up before the card is gone through for new books, so a wake press
    during that work costs none of it. The books found then are still filed."""
    manifest, books = load_seed()
    with sd_card(manifest) as fs:
        fs.enable_sync_on_sleep()
        open_path = fs.open_book(manifest["progress"][7], progress=(1, 0, 1))
        fs.write_recent_books([open_path])
        fs.place(LIBRARY / books[44]["file"], "/Inbox/new.epub")

        output = sleep_sync(fs, timeout_s=120)
        assert "new books of" in output, "the card was not gone through"
        assert output.index("Progress fetch result=") < output.index("new books of"), \
            "the card work ran before the open book's sync"
        assert "Device scan: asked=" in output, "the new book was not asked about"
        assert not fs.path("/Inbox/new.epub").exists(), "the new book was not filed"


@needs(*RECENT_SYNC_SIM_ENVS)
def scenario_sleep_sync_unknown_open_book() -> None:
    """The open book is not in BookOrbit: that is no failed sync. The Home refreshes, the
    other books sync, and the book's reading time stays queued for when BookOrbit has it."""
    manifest, _ = load_seed()
    pulled = manifest["progress"][8]
    now = int(time.time())
    peer_device(manifest).put_progress(pulled["hash"], "/body/DocFragment[5]/body/p[1]/text().0", 0.9, timestamp=now)

    with sd_card(manifest) as fs:
        fs.enable_sync_on_sleep()
        own_path = "/books/own.epub"
        with zipfile.ZipFile(LIBRARY / pulled["file"]) as source, \
                zipfile.ZipFile(fs.path(own_path), "w", zipfile.ZIP_DEFLATED) as own:
            for index, entry in enumerate(source.infolist()):
                own.writestr(entry, source.read(entry))
                # Early in the file, where BookOrbit's content hash samples it.
                if index == 0:
                    own.writestr("own.txt", random.Random(now).randbytes(4096))
        fs.set_open_book(own_path)
        write_progress_bin(fs.progress_file(own_path), 3, 0, 1)
        queue = fs.book_state_dir(fs.path(own_path)) / "bookorbit_stats.bin"
        write_stats_queue(queue, now - 600, 5)
        pulled_path = place_book(fs, pulled, (0, 0, 1))
        fs.write_save_time(pulled["hash"], now - 7200)
        fs.write_recent_books([own_path, pulled_path])

        output = sleep_sync(fs)
        assert "BookOrbit does not have this book" in output, "the server's answer was not understood"
        assert f"Recent book {pulled_path}: took the server's newer position" in output, \
            "the other recent book did not sync"
        assert home_snapshot_header(fs) is not None, "the Home was not refreshed"
        assert queue.exists(), "the reading time of a book the server does not know was thrown away"


@needs(*RECENT_SYNC_SIM_ENVS)
def scenario_sleep_sync_damaged_open_book() -> None:
    """An open book that does not load leaves the rest of the sleep sync to run."""
    manifest, _ = load_seed()
    pulled = manifest["progress"][8]
    now = int(time.time())
    peer_device(manifest).put_progress(pulled["hash"], "/body/DocFragment[5]/body/p[1]/text().0", 0.9, timestamp=now)

    with sd_card(manifest) as fs:
        fs.enable_sync_on_sleep()
        fs.path("/books/damaged.epub").write_bytes(b"not an EPUB " * 300)
        fs.set_open_book("/books/damaged.epub")
        pulled_path = place_book(fs, pulled, (0, 0, 1))
        fs.write_save_time(pulled["hash"], now - 7200)
        fs.write_recent_books([pulled_path])

        output = sleep_sync(fs)
        assert f"Recent book {pulled_path}: took the server's newer position" in output, \
            "the damaged book kept the others from syncing"


@needs(*SLEEP_REPEAT_SIM_ENVS)
def scenario_sleep_sync_outcome() -> None:
    """Each sleep sync leaves how it went for Settings > BookOrbit Sync and for the early retry
    (its timer is armed past the simulator's end: BookOrbitNewBooksTest covers the policy). The
    usual network is tried again before the sync gives up on it."""
    manifest, _ = load_seed()
    with sd_card(manifest) as fs:
        fs.enable_sync_on_sleep()
        fs.open_book(manifest["progress"][2], progress=(4, 0, 1))

        output = sleep_sync(fs, extra_env={"CROSSPOINT_SIM_WIFI_CONNECT": "no-ssid"})
        assert output.count("Joining saved network SimNet") >= 2, "the network was not tried again"
        assert fs.last_sleep_sync() == SYNC_NO_WIFI, f"recorded as {fs.last_sleep_sync()}, not as no Wi-Fi"

        with server_with_failing_progress() as url:
            fs.update_bookorbit(serverUrl=url)
            sleep_sync(fs)
        assert fs.last_sleep_sync() == SYNC_SERVER_FAILED, f"recorded as {fs.last_sleep_sync()}, not as failed"

        fs.update_bookorbit(serverUrl=BASE_URL)
        sleep_sync(fs)
        assert fs.last_sleep_sync() == SYNC_DONE, f"recorded as {fs.last_sleep_sync()}, not as done"


@needs(*RECENT_SYNC_SIM_ENVS)
def scenario_sync_on_open() -> None:
    """With Wi-Fi at Home up, opening a book first pulls its BookOrbit position: the
    server's newer save is where the book opens."""
    manifest, _ = load_seed()
    book = manifest["progress"][8]
    peer = peer_device(manifest)
    now = int(time.time())
    peer.put_progress(book["hash"], "/body/DocFragment[5]/body/p[1]/text().0", 0.9, timestamp=now)

    with sd_card(manifest) as fs:
        sim_path = fs.open_book(book, progress=(0, 0, 1))
        fs.write_save_time(book["hash"], now - 7200)
        fs.write_recent_books([sim_path])
        # Home's first item is the book being read: Confirm opens it once Wi-Fi is up.
        with booted(fs, input_script="9000:CONFIRM:120") as (url, log):
            wait_for_page(url, log)
            deadline = time.monotonic() + 20
            while "Sync on open" not in log():
                assert time.monotonic() < deadline, f"opening the book pulled nothing:\n{log()[-3000:]}"
                time.sleep(0.5)
            time.sleep(2)
            output = log()
        assert f"Sync on open {sim_path}: took the server's newer position" in output, \
            f"the server's newer save did not come down:\n{output[-3000:]}"
        opened_at = output.index("Sync on open")
        assert "-> off" in output[opened_at:], "Wi-Fi at Home stayed on in the book"
        progress = read_progress_bin(fs.progress_file(sim_path))
        assert progress and progress["spine"] == 4, f"the book did not open at the server's position: {progress}"
