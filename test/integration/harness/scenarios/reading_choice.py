"""How a book is being read: asked the first time it opens on the reader (Reading, Rereading or
Just previewing) and changed from the reader menu's Reading Status. Reading and Rereading go to
BookOrbit with the next sync; a preview sends nothing at all."""

from __future__ import annotations

import struct
import time
from pathlib import Path

from server import FRESH_BOOK, admin_book, load_seed, peer_device, sim_device
from sim import LIBRARY, SimFs, presses, run_simulator, sd_card, sleep_sync

from .finished_marks import MARKS_MAGIC, SHORT_PWRBTN_MARK_FINISHED, moved_path, waiting_marks
from .ratings import LIBRARY_SORT_TITLE, SHORT_PWRBTN_LIBRARY, set_server_rating

CHOICE_MAGIC = 0x31435242  # "BRC1", BookReadingChoice::MAGIC
ASKING, READING, REREADING, PREVIEW = 1, 2, 3, 4  # BookReadingChoice::Mode
PENDING = 1
RUN_TIMEOUT_S = 50
ASKED = "Entering activity: ReadingChoice"
# The Library, sorted by title: the card's one book is selected, and Confirm opens it.
OPEN_FROM_LIBRARY = ["5000:POWER:120", "9000:CONFIRM:120"]
# Reading Status on the reader menu's Settings tab, under Status Bars, Controls, Dictionary,
# Render Mode and Indexing Method.
STATUS_ROW = 5


def reading_choice(fs: SimFs, book: dict) -> tuple[int, int] | None:
    """The book's (mode, flags), None without a record."""
    path = fs.state_dir(book["hash"]) / "reading_choice.bin"
    if not path.exists():
        return None
    magic, mode, flags, _ = struct.unpack("<IBBH", path.read_bytes())
    assert magic == CHOICE_MAGIC, f"damaged reading choice: {path.read_bytes()!r}"
    return mode, flags


def place_new_book(fs: SimFs, book: dict) -> str:
    """The book on the card, never opened."""
    sim_path = f"/books/{Path(book['file']).name}"
    fs.place(LIBRARY / book["file"], sim_path)
    fs.update_settings(shortPwrBtn=SHORT_PWRBTN_LIBRARY, librarySortMethod=LIBRARY_SORT_TITLE,
                       releaseNotesSeen=1, recapAfterDays=0)
    return sim_path


def play(fs: SimFs, steps: list[str], **kwargs) -> str:
    return run_simulator(fs, ";".join(steps), choice="none", timeout_s=RUN_TIMEOUT_S, **kwargs)


def scenario_reading_choice_reread_of_a_read_book() -> None:
    """A book BookOrbit has as read, new on this reader: the question offers Rereading first,
    the book opens at its start although BookOrbit's position is its end, and the next sync
    turns it to Rereading there."""
    manifest, library = load_seed()
    book = library[FRESH_BOOK["choice_rereading"]]
    _, book_id = admin_book(manifest, book)
    dev = sim_device(manifest)
    peer_device(manifest).put_progress(book["hash"], "/body/DocFragment[5]/body/p[1]/text().0", 1.0,
                                       timestamp=int(time.time()) - 3600)
    dev.set_read_status(book_id, "read")
    with sd_card(manifest) as fs:
        sim_path = place_new_book(fs, book)
        output = play(fs, OPEN_FROM_LIBRARY + ["15000:CONFIRM:120", "22000:QUIT"])
        assert f"First open: {sim_path}" in output, f"the book was not seen as new:\n{output[-3000:]}"
        assert reading_choice(fs, book) == (REREADING, PENDING), \
            f"Rereading was not offered first: {reading_choice(fs, book)}\n{output[-3000:]}"

        fs.enable_sync_on_sleep()
        output = sleep_sync(fs)
        assert f"Reading status sent: book {book_id}, rereading (it was read)" in output, \
            f"the status was not sent:\n{output[-3000:]}"
        assert reading_choice(fs, book) == (REREADING, 0), "the sent status stayed pending"
    assert dev.catalog_book_detail(book_id)["readStatus"] == "rereading", dev.catalog_book_detail(book_id)
    percentage = float(dev.get_progress(book["hash"])["percentage"])
    assert percentage < 0.5, f"the reread did not start over: {percentage}"


def scenario_reading_choice_reread_bookorbit_never_saw() -> None:
    """Rereading a book BookOrbit never had as read: it is marked read first, which is the only
    way BookOrbit makes it a reread. A second sync sends nothing more."""
    manifest, library = load_seed()
    book = library[FRESH_BOOK["choice_rereading_first"]]
    _, book_id = admin_book(manifest, book)
    dev = sim_device(manifest)
    dev.set_read_status(book_id, "unread")
    with sd_card(manifest) as fs:
        place_new_book(fs, book)
        play(fs, OPEN_FROM_LIBRARY + ["15000:RIGHT:120", "16500:CONFIRM:120", "23000:QUIT"])
        assert reading_choice(fs, book) == (REREADING, PENDING), reading_choice(fs, book)
        fs.enable_sync_on_sleep()
        output = sleep_sync(fs)
        assert "rereading (it was unread)" in output, f"the status was not sent:\n{output[-3000:]}"
        assert dev.catalog_book_detail(book_id)["readStatus"] == "rereading", dev.catalog_book_detail(book_id)
        assert "Reading status sent" not in sleep_sync(fs), "the status was sent twice"


def scenario_reading_choice_preview_sends_nothing() -> None:
    """A book only being previewed: no status, position, rating or finished mark reaches
    BookOrbit from a sleep sync, and BookOrbit Sync refuses it. Once the reader menu's Reading
    Status says Reading, all of it goes up."""
    manifest, library = load_seed()
    book = library[FRESH_BOOK["choice_preview"]]
    _, book_id = admin_book(manifest, book)
    dev = sim_device(manifest)
    dev.set_read_status(book_id, "unread")
    set_server_rating(manifest, book_id, None)
    with sd_card(manifest) as fs:
        sim_path = place_new_book(fs, book)
        output = play(fs, OPEN_FROM_LIBRARY + [
            "15000:RIGHT:120", "16000:RIGHT:120", "17500:CONFIRM:120",  # Just previewing
            "24000:RIGHT:120", "28000:RIGHT:120", "32000:BACK:120", "35000:QUIT"])        # pages read a few seconds each
        assert reading_choice(fs, book) == (PREVIEW, 0), f"{reading_choice(fs, book)}\n{output[-3000:]}"
        queue = fs.stats_queue(book["hash"])
        assert not queue.exists(), "reading time of a preview was kept for BookOrbit"

        # Marked finished and rated while previewing.
        fs.set_asleep_in_book(sim_path)
        fs.update_settings(shortPwrBtn=SHORT_PWRBTN_MARK_FINISHED)
        output = play(fs, ["8000:POWER:120", "11000:QUIT"], wake_into_reader=True)
        assert "Not for BookOrbit, only previewed" in output, f"the mark was kept:\n{output[-3000:]}"
        (fs.crosspoint / "book_ratings.txt").write_text(f"{book['hash']} 4 1 {book_id}\n")
        (fs.crosspoint / "finished_marks.bin").write_bytes(
            struct.pack("<IHBB", MARKS_MAGIC, 1, 1, 0) + book["hash"].encode() + b"\x01")

        fs.enable_sync_on_sleep()
        fs.set_open_book(sim_path)
        output = sleep_sync(fs)
        assert "The open book is only previewed: not synced" in output, output[-3000:]
        assert f"Recent book {sim_path}: only previewed, not synced" in output, output[-3000:]
        detail = dev.catalog_book_detail(book_id)
        assert detail["readStatus"] == "unread" and not detail["rating"], f"the preview reached BookOrbit: {detail}"
        assert dev.get_progress(book["hash"]).get("percentage") is None, "the preview's position reached BookOrbit"
        assert len(waiting_marks(fs)) == 1, "the held mark was dropped"

        # Reading after all.
        sim_path = moved_path(output, sim_path)
        fs.set_asleep_in_book(sim_path)
        fs.write_settings(releaseNotesSeen=1, recapAfterDays=0)
        output = play(fs, [
            "8000:CONFIRM:120",                              # the reader menu, on its More tab
            "9500:DOWN:120", "10500:DOWN:120",               # Settings
            *presses(11500, "RIGHT:120", STATUS_ROW + 1, 500),  # the first press only focuses the list
            "15500:CONFIRM:120",                             # Reading Status, on Just previewing
            "17500:RIGHT:120", "19000:CONFIRM:120",          # round to Reading
            "24000:QUIT"], wake_into_reader=True)
        assert reading_choice(fs, book) == (READING, PENDING), f"{reading_choice(fs, book)}\n{output[-3000:]}"
        assert waiting_marks(fs) == [], "the older finished mark would undo the new answer"
        fs.enable_sync_on_sleep()
        fs.set_open_book(sim_path)
        output = sleep_sync(fs)
        assert f"Reading status sent: book {book_id}, reading (it was unread)" in output, output[-3000:]
        detail = dev.catalog_book_detail(book_id)
        assert detail["readStatus"] == "reading" and detail["rating"] == 4, detail
        assert dev.get_progress(book["hash"]).get("percentage") is not None, "the position did not go up"


def scenario_reading_choice_back_asks_again() -> None:
    """Back on the question leaves the book closed. Without an answer nothing of it syncs, even
    as the open book, and it asks again at the next open. A book read here before the question
    existed opens without it."""
    manifest, library = load_seed()
    book = library[FRESH_BOOK["choice_asked_again"]]
    dev = sim_device(manifest)
    with sd_card(manifest) as fs:
        sim_path = place_new_book(fs, book)
        output = play(fs, OPEN_FROM_LIBRARY + ["13000:BACK:120", "16000:QUIT"])
        assert ASKED in output and "Entering activity: EpubReader" not in output, output[-3000:]
        assert reading_choice(fs, book) == (ASKING, 0), reading_choice(fs, book)

        fs.enable_sync_on_sleep()
        fs.set_open_book(sim_path)
        sleep_sync(fs)
        assert dev.get_progress(book["hash"]).get("percentage") is None, "a book without an answer was synced"
        assert reading_choice(fs, book) == (ASKING, 0), reading_choice(fs, book)

        fs.write_settings(shortPwrBtn=SHORT_PWRBTN_LIBRARY, librarySortMethod=LIBRARY_SORT_TITLE,
                          releaseNotesSeen=1, recapAfterDays=0)
        output = play(fs, OPEN_FROM_LIBRARY + ["13000:CONFIRM:120", "19000:QUIT"])
        assert ASKED in output and "Entering activity: EpubReader" in output, output[-3000:]
        assert reading_choice(fs, book) == (READING, PENDING), reading_choice(fs, book)

    with sd_card(manifest) as fs:
        place_new_book(fs, book)
        fs.open_book(book, progress=(1, 0, 10))
        fs.set_open_book("")
        output = play(fs, OPEN_FROM_LIBRARY + ["16000:QUIT"])
        assert "Entering activity: EpubReader" in output, f"the book did not open:\n{output[-3000:]}"
        assert ASKED not in output and reading_choice(fs, book) is None, "a book read before was asked about"
