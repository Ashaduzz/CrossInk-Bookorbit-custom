"""The BookOrbit Home widgets added by Little Library: offered on the web portal's Home
Screen tab with their names, drawn in its preview and on the reader, and opening what they
promise."""

from __future__ import annotations

import datetime
import json
import os
import re
import struct
import time
import urllib.request
import zipfile
from pathlib import Path

from formats import write_progress_bin
from server import FRESH_BOOK, admin_book, load_seed, request_json
from sim import LIBRARY, file_transfer_portal, presses, run_simulator, sd_card, tile_overflows

from .downloads import opened_book, series_copy
from .home import (HOME_FIRST_CUSTOM_LAYOUT, HOME_LAYOUT_MOSAIC, HOME_TEMPLATE, post_home_pages,
                   read_home_page_entries, write_home_pages)
from .ratings import LIBRARY_SORT_TITLE, RATINGS_FILE, SHORT_PWRBTN_LIBRARY, path_hash

# BookOrbitHomePages::Widget, appended after the twenty upstream ones.
NEW_WIDGETS = {"today": 20, "battery": 21, "update_ready": 22, "shortcuts": 23, "battery_use": 24,
               "peek_page": 25, "dog_ears": 26, "words_looked_up": 27, "book_stats": 28, "next_in_series": 29,
               "this_month": 30, "reading_speed": 31, "finished_this_year": 32, "most_read": 33,
               "rate_these": 34, "favourites": 35, "ratings_summary": 36,
               "downloads": 37, "pick_for_me": 38, "gathering_dust": 39, "to_read_pile": 40, "series_progress": 41}
# EpubReaderMenuAction::VIEW_BOOKMARKS, the action the Dog-ears tile opens the book on.
VIEW_BOOKMARKS = 22
NEW_WIDGET_NAMES = {20: "Today", 21: "Battery", 22: "Updates", 23: "Shortcuts", 24: "Battery Use"}


def scenario_home_device_widgets() -> None:
    """Today, Battery, Updates, Shortcuts and Battery use: the portal lists them by name,
    previews a Home page made of them and saves it; the reader then draws that page, and
    Confirm on its first tile, Battery, opens Battery Use."""
    manifest, _ = load_seed()
    with sd_card(manifest) as fs:
        fs.write_settings()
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


def scenario_home_book_widgets() -> None:
    """Peek page, Dog-ears, Words looked up, Book stats and Next in series read the current
    book: a page dog-eared in the reader shows on Home's Dog-ears tile, and Confirm on that
    tile opens the book on its bookmark list."""
    manifest, library = load_seed()
    book = library[FRESH_BOOK["home_book_widgets"]]
    with sd_card(manifest) as fs:
        fs.write_settings(releaseNotesSeen=1, recapAfterDays=0)
        sim_path = fs.open_book(book, progress=(1, 0, 10))
        fs.set_asleep_in_book(sim_path)
        # Holding Confirm in the book dog-ears its page.
        output = run_simulator(fs, "8000:CONFIRM:900;11000:QUIT", choice="none", timeout_s=40, wake_into_reader=True)
        assert fs.bookmarks_store(book["hash"]).exists(), f"holding Confirm left no bookmark:\n{output[-3000:]}"

        fs.set_open_book(sim_path)
        slots = [NEW_WIDGETS[name] for name in ("dog_ears", "peek_page", "words_looked_up", "book_stats",
                                                 "next_in_series")]
        write_home_pages(fs, {0: (HOME_LAYOUT_MOSAIC, slots)})
        output = run_simulator(fs, "4000:QUIT", choice="none", timeout_s=30)
        assert "Home book: peek 0, dog-ears 1" in output, f"Home did not read the dog-ear:\n{output[-3000:]}"
        assert "Home book series:" in output, "Home did not look for the next in series"

        output = run_simulator(fs, "4000:CONFIRM:120;9000:QUIT", choice="none", timeout_s=40)
        assert f"External reader menu action {VIEW_BOOKMARKS}" in output, \
            f"Confirm on Dog-ears did not open the bookmark list:\n{output[-3000:]}"


def write_book_stats(fs, sim_path: str, seconds: int, pages: int,
                     finished: datetime.date | None = None) -> None:
    """A book's reading stats in the reader's version 4 layout (BookReadingStats.cpp), which
    it still reads and moves to its current file."""
    finished_date = (finished.year, finished.month, finished.day) if finished else (0, 0, 0)
    data = struct.pack("<BHIIBHHB", 4, 3, seconds, pages, 1 if finished else 0, seconds // max(pages, 1), pages, 0)
    data += struct.pack("<HBB", 0, 0, 0) + struct.pack("<HBB", *finished_date) + bytes(4 * 4 + 7 * 4)
    assert len(data) == 69, len(data)
    cache = fs.epub_cache_dir(sim_path)
    cache.mkdir(parents=True, exist_ok=True)
    (cache / "stats_v4.bin").write_bytes(data)


def scenario_home_reading_widgets() -> None:
    """This month, Reading speed, Finished this year and Most read: the portal lists them by
    name; Home reads each recent book's stats for the two lists, ranking three books by time
    and the two finished this year, and Confirm on Most read's top row opens the book read most."""
    manifest, library = load_seed()
    with sd_card(manifest) as fs:
        fs.write_settings(releaseNotesSeen=1)
        today = datetime.date.today()
        most = fs.open_book(library[FRESH_BOOK["home_most_read"]])
        latest = fs.open_book(library[FRESH_BOOK["home_finished_latest"]])
        earlier = fs.open_book(library[FRESH_BOOK["home_finished_earlier"]])
        write_book_stats(fs, most, 3 * 3600, 400)
        write_book_stats(fs, latest, 2 * 3600, 300, finished=today)
        write_book_stats(fs, earlier, 1800, 90, finished=today.replace(month=1, day=1))
        fs.write_recent_books([latest, earlier, most])
        fs.set_open_book("")

        with file_transfer_portal(fs) as url:
            with urllib.request.urlopen(url + "/api/home-pages", timeout=20) as response:
                offered = {w["id"]: w["name"] for w in json.load(response)["widgets"]}
        names = {30: "This month", 31: "Reading speed", 32: "Finished this year", 33: "Most read"}
        for widget, name in names.items():
            assert offered.get(widget) == name, (widget, offered.get(widget))

        slots = [NEW_WIDGETS[name] for name in ("most_read", "finished_this_year", "this_month", "reading_speed")]
        write_home_pages(fs, {0: (HOME_LAYOUT_MOSAIC, slots)})
        output = run_simulator(fs, "4000:CONFIRM:120;9000:QUIT", choice="none", timeout_s=40)
        assert "Home recent stats: most read 3, finished this year 2" in output, \
            f"Home did not rank the recent books:\n{output[-3000:]}"
        state = json.loads((fs.crosspoint / "state.json").read_text())
        assert state.get("openEpubPath") == most, f"Confirm on Most read did not open {most}: {state}"


def scenario_home_ratings_widgets() -> None:
    """Rate these, Your favourites and Ratings summary (PSRAM boards, which keep ratings): the
    portal lists them by name; Home counts the rated books and finds the best ones in the
    Library index, lists the finished book with no rating, and Confirm on that row opens the
    star picker, whose 4.5 stars save and take the book off the list."""
    manifest, library = load_seed()
    with sd_card(manifest) as fs:
        # Power opens the Library; sorted by title, it builds its index (Recently Read does not).
        fs.write_settings(releaseNotesSeen=1, shortPwrBtn=SHORT_PWRBTN_LIBRARY, librarySortMethod=LIBRARY_SORT_TITLE)
        to_rate_book = library[FRESH_BOOK["home_rate_these"]]
        best_book = library[FRESH_BOOK["home_favourite_best"]]
        next_book = library[FRESH_BOOK["home_favourite_next"]]
        to_rate = fs.open_book(to_rate_book)
        best = fs.open_book(best_book)
        second = fs.open_book(next_book)
        write_book_stats(fs, to_rate, 3600, 200, finished=datetime.date.today())
        fs.write_recent_books([to_rate, best, second])
        fs.set_open_book("")
        (fs.crosspoint / RATINGS_FILE).write_text(
            f"{next_book['hash']} 3 0 0 {path_hash(second)}\n{best_book['hash']} 4.5 0 0 {path_hash(best)}\n")

        with file_transfer_portal(fs) as url:
            with urllib.request.urlopen(url + "/api/home-pages", timeout=20) as response:
                offered = {w["id"]: w["name"] for w in json.load(response)["widgets"]}
        names = {34: "Rate these", 35: "Your favourites", 36: "Ratings summary"}
        for widget, name in names.items():
            assert offered.get(widget) == name, (widget, offered.get(widget))

        # The Library builds its index, where Your favourites finds the rated books.
        run_simulator(fs, "4000:POWER:120;8000:QUIT", choice="none", timeout_s=30)
        slots = [NEW_WIDGETS[name] for name in ("rate_these", "favourites", "ratings_summary")]
        write_home_pages(fs, {0: (HOME_LAYOUT_MOSAIC, slots)})
        script = ";".join([
            "4000:CONFIRM:120",  # Rate these' first row: the picker, on "No rating"
            *presses(6000, "UP:120", 2, 400),
            "7500:CONFIRM:120",  # 5, then 4.5 stars
            "12000:QUIT",
        ])
        output = run_simulator(fs, script, choice="none", timeout_s=40)
        assert "Home ratings: 2 rated, 2 favourites, 1 to rate" in output, \
            f"Home did not read the ratings:\n{output[-3000:]}"
        assert f"Rating saved: 4.5 stars for {to_rate_book['hash']}" in output, \
            f"Confirm on Rate these did not rate the book:\n{output[-3000:]}"
        assert "Home ratings: 3 rated, 3 favourites, 0 to rate" in output, \
            f"Home did not take the rated book off the list:\n{output[-3000:]}"


LIBRARY_SORT_TITLE = 1  # Recently Read lists the recent books without the index


def scenario_home_library_widgets() -> None:
    """Downloads, Pick for me, Gathering dust, To-read pile and Series progress: the portal
    lists them by name; once the Library has its index, Home's pass over the card finds the
    two books never opened and the one left two months ago (not the one read today), reads
    Download Missing Books' last report, and Confirm on Gathering dust opens the dusty book."""
    manifest, library = load_seed()
    with sd_card(manifest) as fs:
        fs.write_settings(releaseNotesSeen=1, shortPwrBtn=SHORT_PWRBTN_LIBRARY, librarySortMethod=LIBRARY_SORT_TITLE)
        fs.update_bookorbit(autoDownload=True)
        dusty = fs.open_book(library[FRESH_BOOK["home_dusty"]])
        read_today = fs.open_book(library[FRESH_BOOK["home_read_today"]])
        for name in ("home_unread_first", "home_unread_second"):
            book = library[FRESH_BOOK[name]]
            fs.place(LIBRARY / book["file"], f"/books/{Path(book['file']).name}")
        two_months_ago = time.time() - 60 * 86400
        os.utime(fs.progress_file(dusty), (two_months_ago, two_months_ago))
        fs.write_recent_books([read_today, dusty])
        fs.set_open_book("")
        (fs.crosspoint / "bookorbit_auto_download_last.txt").write_text(
            "Download Missing Books: 120 listed, 3 downloaded, stopped for the battery is low\n"
            "BOAD2 120 3 9 0 3 2026-12-01\n")

        with file_transfer_portal(fs) as url:
            with urllib.request.urlopen(url + "/api/home-pages", timeout=20) as response:
                offered = {w["id"]: w["name"] for w in json.load(response)["widgets"]}
        names = {37: "Downloads", 38: "Pick for me", 39: "Gathering dust", 40: "To-read pile", 41: "Series progress"}
        for widget, name in names.items():
            assert offered.get(widget) == name, (widget, offered.get(widget))

        # The Library builds its index the first time it opens.
        output = run_simulator(fs, "4000:POWER:120;12000:QUIT", choice="none", timeout_s=40)
        assert (fs.crosspoint / "library.idx").exists(), f"the Library built no index:\n{output[-3000:]}"

        slots = [NEW_WIDGETS[name] for name in ("gathering_dust", "pick_for_me", "to_read_pile", "series_progress",
                                                 "downloads")]
        write_home_pages(fs, {0: (HOME_LAYOUT_MOSAIC, slots)})
        output = run_simulator(fs, "4000:CONFIRM:120;9000:QUIT", choice="none", timeout_s=40)
        assert "Card books: 2 unopened, 1 gathering dust" in output, \
            f"Home did not sort the card's books:\n{output[-3000:]}"
        assert "Home downloads: on 1, report 1, got 3, left 9" in output, \
            f"Home did not read the downloads report:\n{output[-3000:]}"
        assert (fs.crosspoint / "home_card_books.bin").exists(), "Home did not save its pass over the card"
        state = json.loads((fs.crosspoint / "state.json").read_text())
        assert state.get("openEpubPath") == dusty, f"Confirm on Gathering dust did not open {dusty}: {state}"


HOME_SERIES = "Home Saga"


def scenario_home_series_widgets() -> None:
    """Next in series and Series progress find the series in the card's own books, never in
    BookOrbit's list of it: with books 1 and 2 on the card (book 1's series written in lower
    case) and book 2 open, Home reads "book 2 of 2" from the card alone. The third book is only
    on BookOrbit, so Confirm on Next in series finds it there by the series' number, downloads
    it and opens it."""
    manifest, books = load_seed()
    first, second, third = (books[FRESH_BOOK[name]] for name in
                            ("home_series_first", "home_series_second", "home_series_third"))
    # One login for the three: BookOrbit throttles logins.
    admin, first_id = admin_book(manifest, first)
    ids = [first_id]
    for book in (second, third):
        found = admin.find_book_ids([book["title"], Path(book["file"]).stem])
        assert found, f"the server does not list {book['file']}"
        ids.append(next(iter(found.values())))
    for book_id, number in zip(ids, ("1", "2", "3")):
        request_json("PATCH", admin.api(f"/books/{book_id}/metadata"), admin._headers(),
                     {"seriesName": HOME_SERIES, "seriesIndex": number}, ok=(200,))

    with sd_card(manifest, download_folder="/Downloads") as fs:
        fs.update_settings(releaseNotesSeen=1, recapAfterDays=0, shortPwrBtn=SHORT_PWRBTN_LIBRARY,
                           librarySortMethod=LIBRARY_SORT_TITLE)
        series_copy(fs, first, "/books/one.epub", "1", series=HOME_SERIES.lower())
        two = series_copy(fs, second, "/books/two.epub", "2", series=HOME_SERIES)
        write_progress_bin(fs.progress_file(two), 1, 0, 10)
        fs.write_recent_books([two])
        fs.set_open_book("")

        # The Library builds its index the first time it opens.
        output = run_simulator(fs, "4000:POWER:120;12000:QUIT", choice="none", timeout_s=40)
        assert (fs.crosspoint / "library.idx").exists(), f"the Library built no index:\n{output[-3000:]}"

        write_home_pages(fs, {0: (HOME_LAYOUT_MOSAIC, [NEW_WIDGETS["next_in_series"], NEW_WIDGETS["series_progress"]])})
        output = run_simulator(fs, "4000:CONFIRM:120;40000:QUIT", choice="none", timeout_s=70)
        assert f"series '{HOME_SERIES}' 0 of 2 read, reading book 2" in output, \
            f"Series progress did not count the card's two books:\n{output[-3000:]}"
        assert f"Home book series: '{HOME_SERIES}' #2, next on card: none" in output, \
            f"Next in series did not look on the card:\n{output[-3000:]}"
        assert "Home series:" not in output, f"Home still read BookOrbit's series list:\n{output[-3000:]}"
        index = {book_id: path for book_id, path, _ in fs.read_download_index()}
        assert ids[2] in index and fs.path(index[ids[2]]).exists(), "Next in series did not download the third book"
        assert opened_book(fs) == index[ids[2]], f"the download did not open: {opened_book(fs)!r}"


# A tile of each size a layout can hold, on one page: large, medium, wide, two small, full width.
EVERY_TILE_SIZE = [[0, 0, 4, 2], [0, 2, 2, 2], [2, 2, 2, 1], [2, 3, 1, 1], [3, 3, 1, 1], [0, 4, 4, 1]]
# BookOrbitHomePages::Widget: the shelf of a list from BookOrbit, which the portal offers by its source.
SHELF_WIDGET = 14
# The last one breaks before its number in a half-width tile, under letters that reach below their line.
LONG_TITLES = ("The Extraordinarily Long and Complete Unabridged Chronicle, Volume {}", "Incomprehensibilities {}",
               "Integrating Joyfully {}")
LONG_AUTHOR = "Bartholomew Featherstonehaugh-Cholmondeley and Others"


def retitled_copy(fs, book: dict, sim_path: str, title: str, author: str, number: int) -> str:
    """A library book on the card with another title and author, number `number` of a series."""
    dest = fs.path(sim_path)
    dest.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(LIBRARY / book["file"]) as src, zipfile.ZipFile(dest, "w") as out:
        for item in src.infolist():
            data = src.read(item.filename)
            if item.filename.endswith(".opf"):
                opf = re.sub(r"<dc:title>.*?</dc:title>", f"<dc:title>{title}</dc:title>", data.decode())
                opf = re.sub(r"<dc:creator>.*?</dc:creator>", f"<dc:creator>{author}</dc:creator>", opf)
                opf = opf.replace("</metadata>", '<meta name="calibre:series" content="The Complete Collected Cycle"/>'
                                  f'<meta name="calibre:series_index" content="{number}"/></metadata>', 1)
                data = opf.encode()
            out.writestr(item, data)
    return sim_path


def write_huge_reading_totals(fs) -> None:
    """Years of heavy reading: 23 hours a day for 300 days, in the device's own statistics."""
    last_day = (datetime.date.today() - datetime.date(2000, 1, 1)).days
    slots = [0] * 371  # ten-second units, a slot a day
    for back in range(300):
        slots[(last_day - back) % 371] = (23 * 60 + 17) * 6
    quarters = struct.pack("<4I", 9_000_000, 3_000_000, 15_000_000, 6_000_000)
    (fs.crosspoint / "daily_minutes.bin").write_bytes(
        b"BODM" + bytes([1, 0, 0, 0]) + struct.pack("<I", last_day) + quarters + struct.pack("<371H", *slots) * 2)
    (fs.crosspoint / "global_stats.bin").write_bytes(
        struct.pack("<B4I", 3, 18432, 5231 * 3600, 284310, 1287) + quarters + struct.pack("<7I", 9, 7, 8, 5, 9, 12, 10)
        + struct.pack("<I", last_day) + bytes([0xFF] * 92) + struct.pack("<H", 1310))


def scenario_home_tile_text() -> None:
    """No Home widget's text, figures or pictures leave their tile or run into each other: each
    widget is drawn at every tile size, for books with very long titles and authors and
    figures of years of reading, and the simulator's own check of the tiles finds nothing."""
    manifest, library = load_seed()
    with sd_card(manifest) as fs:
        fs.write_settings(releaseNotesSeen=1, recapAfterDays=0, shortPwrBtn=SHORT_PWRBTN_LIBRARY,
                          librarySortMethod=LIBRARY_SORT_TITLE)
        fs.update_bookorbit(autoDownload=True)
        today = datetime.date.today()
        paths = []
        for i, book in enumerate(library[1:10]):
            title = LONG_TITLES[i % len(LONG_TITLES)].format(i + 1)
            path = retitled_copy(fs, book, f"/books/book-{i + 1}.epub", title, LONG_AUTHOR, i + 1)
            paths.append(path)
            if i < 6:
                write_progress_bin(fs.progress_file(path), 1 + i % 4, 3, 12)
                write_book_stats(fs, path, 238 * 3600 + 48 * 60, 12460, finished=today if i in (1, 2) else None)
        long_ago = time.time() - 1245 * 86400
        os.utime(fs.progress_file(paths[5]), (long_ago, long_ago))
        fs.write_recent_books(paths[:5])
        fs.set_open_book(paths[0])
        write_huge_reading_totals(fs)
        write_saved_words(fs, [("antidisestablishmentarian", LONG_TITLES[0].format(1), "opposed to the withdrawal of "
                                "state support or recognition from an established church, above all the Anglican one")])
        (fs.crosspoint / RATINGS_FILE).write_text("".join(
            f"{i:032x} {stars} 0 0 {path_hash(paths[i])}\n" for i, stars in ((3, "4.5"), (6, "5"), (7, "3.5"))))
        (fs.crosspoint / "bookorbit_auto_download_last.txt").write_text(
            f"Download Missing Books\nBOAD2 12846 1250 9999 0 3 {today.isoformat()}\n")
        run_simulator(fs, "4000:POWER:120;9000:QUIT", choice="none", timeout_s=40)  # the Library builds its index

        with file_transfer_portal(fs) as url:
            with urllib.request.urlopen(url + "/api/home-pages", timeout=20) as response:
                widgets = [w["id"] for w in json.load(response)["widgets"] if w["id"] != 0]
            assert len(widgets) >= 40, widgets
            for widget in [*widgets, SHELF_WIDGET]:
                slot = {"w": widget}
                if widget == SHELF_WIDGET:
                    slot["s"] = {"k": 0, "i": "", "n": ""}
                page = {"template": HOME_TEMPLATE["home"], "custom": True, "name": "", "layout": HOME_FIRST_CUSTOM_LAYOUT,
                        "slots": [slot] * len(EVERY_TILE_SIZE)}
                body = {"pages": [page], "layouts": [{"name": "Sizes", "tiles": EVERY_TILE_SIZE}]}
                status, kind, _ = post_home_pages(url, body, "/api/home-pages/preview?page=0")
                assert (status, kind) == (200, "image/bmp"), (widget, status, kind)
        overflows = tile_overflows((fs.root / "simulator.log").read_text(errors="replace"))
        assert not overflows, "\n".join(["text leaves its tile:", *overflows[:20]])


# CrossPointSettings::SHORT_PWRBTN::LOOKUP_WORD: Power opens the word-select overlay in a book.
SHORT_PWRBTN_LOOKUP_WORD = 22
SAVED_WORDS = "saved_words.txt"


def write_test_dictionary(fs, words: set[str]) -> None:
    """A StarDict dictionary in /dictionaries/Test with a plain-text entry for each word:
    "A test meaning of <word>."."""
    folder = fs.path("/dictionaries/Test")
    folder.mkdir(parents=True)
    index, data = bytearray(), bytearray()
    for word in sorted(words, key=lambda w: (w.lower(), w)):
        definition = f"A test meaning of {word}.".encode()
        index += word.encode() + b"\0" + struct.pack(">II", len(data), len(definition))
        data += definition
    (folder / "test.idx").write_bytes(bytes(index))
    (folder / "test.dict").write_bytes(bytes(data))
    (folder / "test.ifo").write_text(
        "StarDict's dict ifo file\nversion=2.4.2\nbookname=Test\n"
        f"wordcount={len(words)}\nidxfilesize={len(index)}\nsametypesequence=m\n")


def book_words(book: dict) -> set[str]:
    """Every word of a library book's text, as written and in lower case."""
    words: set[str] = set()
    with zipfile.ZipFile(LIBRARY / book["file"]) as epub:
        for name in epub.namelist():
            if name.endswith((".xhtml", ".html", ".htm")):
                text = re.sub(r"<[^>]+>", " ", epub.read(name).decode("utf-8", "replace"))
                for word in re.findall(r"[A-Za-z]+", text):
                    words.update((word, word.lower()))
    return words


def write_saved_words(fs, records: list[tuple[str, str, str]]) -> None:
    """My Words' file, oldest first, as (word, book, definition)."""
    lines = [f"{word}\t{book}\t1733500000\t{definition}\n" for word, book, definition in records]
    (fs.crosspoint / SAVED_WORDS).write_text("".join(lines))


def scenario_dictionary_saves_definition() -> None:
    """A word looked up while reading is saved for My Words with the start of its definition
    and the book's title, beside the book's own Lookup History."""
    manifest, library = load_seed()
    book = library[FRESH_BOOK["dictionary_saves_definition"]]
    with sd_card(manifest) as fs:
        fs.write_settings(releaseNotesSeen=1, recapAfterDays=0, shortPwrBtn=SHORT_PWRBTN_LOOKUP_WORD)
        write_test_dictionary(fs, book_words(book))
        sim_path = fs.open_book(book, progress=(1, 0, 10))
        fs.set_asleep_in_book(sim_path)
        fs.write_recent_books([sim_path])
        # The reader menu finds the dictionary and selects it; then Power opens word select on
        # the page, and Confirm looks up the highlighted word.
        output = run_simulator(fs, "8000:CONFIRM:120;10500:BACK:120;13000:POWER:120;16000:CONFIRM:120;21000:QUIT",
                               choice="none", timeout_s=45, wake_into_reader=True)
        saved = fs.crosspoint / SAVED_WORDS
        assert saved.exists(), f"the lookup saved no word:\n{output[-3000:]}"
        word, title, saved_at, definition = saved.read_text().rstrip("\n").split("\t")
        assert definition == f"A test meaning of {word}.", (word, definition)
        assert title and title != Path(sim_path).name, f"the record has no book title: {title!r}"
        assert int(saved_at) > 0, "the record has no time"
        assert (fs.epub_cache_dir(sim_path) / "dictionary_history.txt").exists(), "Lookup History lost the word"


def scenario_my_words() -> None:
    """The Words looked up tile reads My Words (each word once, newest first) and opens it;
    a word shows its saved definition with no dictionary on the card, and holding Confirm on
    a word deletes every record of it."""
    manifest, _ = load_seed()
    with sd_card(manifest) as fs:
        fs.write_settings(releaseNotesSeen=1)
        fs.set_open_book("")
        write_saved_words(fs, [("lantern", "Old Book", "A lamp with a case."),
                               ("harbour", "Sea Book", "A sheltered port."),
                               ("Lantern", "New Book", "A light carried by hand.")])
        write_home_pages(fs, {0: (HOME_LAYOUT_MOSAIC, [NEW_WIDGETS["words_looked_up"]])})

        output = run_simulator(fs, "4000:CONFIRM:120;7000:CONFIRM:120;10000:QUIT", choice="none", timeout_s=30)
        assert "Home words: 2" in output, f"Home did not read My Words:\n{output[-3000:]}"
        assert "My Words: 2 words" in output, f"the tile did not open My Words:\n{output[-3000:]}"
        assert "My Words: showing Lantern" in output, f"the newest word did not open:\n{output[-3000:]}"

        output = run_simulator(fs, "4000:CONFIRM:120;7000:CONFIRM:1500;9800:DOWN:120;10800:CONFIRM:120;13000:QUIT", choice="none",
                               timeout_s=30)
        left = (fs.crosspoint / SAVED_WORDS).read_text()
        assert "antern" not in left and "harbour" in left, f"the delete left {left!r}:\n{output[-3000:]}"
