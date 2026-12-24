"""Books marked finished by hand. BookOrbit turns a book to Read by itself only from the
progress it receives (98% and up), so the device sends the mark too
(PUT /plugin/catalog/books/:id/read-status): from /.crosspoint/finished_marks.bin, with the
next sleep sync or manual sync."""

from __future__ import annotations

import datetime
import struct

from server import FRESH_BOOK, admin_book, load_seed, sim_device
from sim import SimFs, run_simulator, sd_card, sleep_sync, sync

from .home_widgets import write_book_stats

SHORT_PWRBTN_MARK_FINISHED = 9  # CrossPointSettings::SHORT_PWRBTN::MARK_FINISHED
MARKS_MAGIC = 0x314D4642  # "BFM1"
HALFWAY = (2, 0, 1)  # of the fixture's 5 spine items: far below BookOrbit's own finish threshold


def waiting_marks(fs: SimFs) -> list[tuple[str, int]]:
    raw = (fs.crosspoint / "finished_marks.bin").read_bytes()
    magic, count, _, _ = struct.unpack_from("<IHBB", raw)
    assert magic == MARKS_MAGIC and len(raw) == 8 + 33 * count, f"damaged marks file: {raw[:16]!r}, {len(raw)} bytes"
    return [(raw[8 + 33 * i:40 + 33 * i].decode(), raw[40 + 33 * i]) for i in range(count)]


def press_mark_finished(fs: SimFs, sim_path: str) -> str:
    """Mark as Finished on the open book, from its power-button shortcut."""
    fs.set_asleep_in_book(sim_path)
    fs.update_settings(shortPwrBtn=SHORT_PWRBTN_MARK_FINISHED, recapAfterDays=0)
    return run_simulator(fs, "8000:POWER:120;11000:QUIT", choice="none", timeout_s=40, wake_into_reader=True)


def moved_path(output: str, sim_path: str) -> str:
    """Where the sleep sync's device scan filed the book."""
    for line in output.splitlines():
        if f"Moved {sim_path} -> " in line:
            return line.split(" -> ", 1)[1].strip()
    return sim_path


def scenario_finished_mark_reaches_bookorbit() -> None:
    """A book marked finished halfway through: the sleep sync sends its position, then the
    mark, and BookOrbit shows it as Read although it is far from the end. A later sync sends
    nothing more, and marking it unfinished takes Read away again."""
    manifest, library = load_seed()
    book = library[FRESH_BOOK["finished_mark"]]
    _, book_id = admin_book(manifest, book)
    dev = sim_device(manifest)
    dev.set_read_status(book_id, "unread")
    with sd_card(manifest) as fs:
        sim_path = fs.open_book(book, progress=HALFWAY)
        output = press_mark_finished(fs, sim_path)
        assert f"Marked finished for BookOrbit: {sim_path}" in output, f"the mark was not kept:\n{output[-3000:]}"
        assert waiting_marks(fs) == [(book["hash"], 1)], waiting_marks(fs)

        fs.enable_sync_on_sleep()
        fs.set_open_book(sim_path)
        output = sleep_sync(fs)
        sent = f"Finished mark sent: book {book_id} is read"
        assert sent in output, f"the sleep sync did not send the mark:\n{output[-3000:]}"
        percentage = float(dev.get_progress(book["hash"])["percentage"])
        assert percentage < 0.9, f"the book was not far from its end: {percentage}"
        assert dev.catalog_book_detail(book_id)["readStatus"] == "read", dev.catalog_book_detail(book_id)
        assert waiting_marks(fs) == [], "the sent mark stayed queued"

        output += sleep_sync(fs)
        assert output.count("Finished mark sent") == 1, "the mark was sent twice"
        assert dev.catalog_book_detail(book_id)["readStatus"] == "read", "the next sync undid the mark"

        sim_path = moved_path(output, sim_path)
        press_mark_finished(fs, sim_path)
        assert waiting_marks(fs) == [(book["hash"], 0)], waiting_marks(fs)
        fs.enable_sync_on_sleep()
        fs.set_open_book(sim_path)
        output = sleep_sync(fs)
        assert f"Finished mark sent: book {book_id} is being read" in output, "the book was not marked unfinished"
        assert dev.catalog_book_detail(book_id)["readStatus"] in ("reading", "rereading"), \
            dev.catalog_book_detail(book_id)["readStatus"]


def scenario_finished_before_marks_were_sent() -> None:
    """A book marked finished on firmware that never told BookOrbit: the first sleep sync finds
    it on the card, whether or not it was opened lately, and sends its mark, once."""
    manifest, library = load_seed()
    book = library[FRESH_BOOK["finished_earlier"]]
    _, book_id = admin_book(manifest, book)
    dev = sim_device(manifest)
    dev.set_read_status(book_id, "reading")
    with sd_card(manifest) as fs:
        fs.enable_sync_on_sleep()
        sim_path = fs.open_book(book, progress=HALFWAY)
        write_book_stats(fs, sim_path, 3600, 90, finished=datetime.date.today())
        fs.set_open_book("")
        output = sleep_sync(fs)
        assert "Queued 1 books finished earlier" in output, f"the finished book was not found:\n{output[-3000:]}"
        assert dev.catalog_book_detail(book_id)["readStatus"] == "read", dev.catalog_book_detail(book_id)

        # Set back to unread in BookOrbit: the reader does not insist.
        dev.set_read_status(book_id, "unread")
        output = sleep_sync(fs)
        assert "books finished earlier" not in output and "Finished mark" not in output, "the old mark was sent again"
        assert dev.catalog_book_detail(book_id)["readStatus"] == "unread", dev.catalog_book_detail(book_id)


def scenario_finished_mark_in_manual_sync() -> None:
    """BookOrbit Sync, run by hand from the book, sends the mark before the book's position; the
    position that follows does not turn the book back to being read."""
    manifest, library = load_seed()
    book = library[FRESH_BOOK["finished_manual_sync"]]
    _, book_id = admin_book(manifest, book)
    dev = sim_device(manifest)
    dev.set_read_status(book_id, "unread")
    with sd_card(manifest) as fs:
        fs.open_book(book, progress=HALFWAY)
        (fs.crosspoint / "finished_marks.bin").write_bytes(
            struct.pack("<IHBB", MARKS_MAGIC, 1, 1, 0) + book["hash"].encode() + b"\x01")
        output = sync(fs, choice="upload")
        assert f"Finished mark sent: book {book_id} is read" in output, f"no mark sent:\n{output[-3000:]}"
        assert waiting_marks(fs) == [], "the sent mark stayed queued"
    assert dev.get_progress(book["hash"]).get("percentage") is not None, "the position did not go up"
    assert dev.catalog_book_detail(book_id)["readStatus"] == "read", dev.catalog_book_detail(book_id)
