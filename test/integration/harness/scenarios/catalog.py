"""The BookOrbit catalog: browsing its sections and listings, which EPUBs it lists, sorts,
filters and list sections, long listings kept to a window of pages, and downloads with
the book actions around them.

Browsing never silent-reboots before exit, so input scripts drive it end to end and the
scenarios assert through the list cache the browser writes for each screen it loaded. A
new book downloads in the background while the listing stays up.
"""

from __future__ import annotations

import json
import re
from pathlib import Path

from formats import book_listings, listings_by_key, read_progress_bin, write_progress_bin
from server import load_seed, sim_device, want_to_read_epubs
from sim import TO_ALL_BOOKS, TO_CATALOG, presses, run_simulator, sd_card

# The catalog root's rows, from the top: Continue Reading, All Books, Series, Authors and
# Want to Read (when the server has that shelf). Nothing else.
ROOT_SECTIONS = ["continue-reading", "all-books", "series", "authors"]

LISTING_PAGE_LOG = re.compile(r"Listing page (\d+) from (cache|server): (\d+) rows in memory from row (\d+)")
QUEUED_LOG = re.compile(r"Queued book (\d+) for download")


def background_download(output: str, book_id: int | None = None) -> int:
    """The book Confirm queued, downloaded behind the listing. Returns its id."""
    queued = QUEUED_LOG.search(output)
    assert queued, "Confirm queued no download"
    queued_id = int(queued.group(1))
    if book_id is not None:
        assert queued_id == book_id, f"queued book {queued_id}, not {book_id}"
    assert f"Background download of book {queued_id} done" in output, \
        f"the background download of book {queued_id} did not finish:\n{output[-3000:]}"
    return queued_id


def scenario_catalog_hides_non_epub() -> None:
    """The catalog lists only books it can download: the audiobook-only record,
    which shares an EPUB's title and author, is absent, while the book holding
    both an EPUB and an audio file stays. The seed marks the audiobook as being
    read, so an unfiltered listing would show it among Continue reading and count
    it in All books. The root's two book counts must match those EPUB listings,
    not the dashboard's all-format totals, and Continue reading lists only the
    books being read. Expected numbers come from the server's own filtered
    listings."""
    manifest, _ = load_seed()
    non_epub = manifest["non_epub"]
    server = sim_device(manifest)
    epub_total = server.catalog_page(size=1, format="epub")["total"]
    reading_total = server.catalog_page(size=1, format="epub", readStatus="reading")["total"]
    # Guards on the fixture itself: without these gaps the test proves nothing.
    assert server.catalog_page(size=1)["total"] > epub_total, "the seed holds no non-EPUB book"
    assert server.catalog_page(size=1, readStatus="reading")["total"] > reading_total, \
        "the seeded audiobook is not marked as being read"
    assert reading_total <= 20, "Continue reading no longer fits on one page; check whole pages"

    with sd_card(manifest) as fs:  # no open book: boots to home
        script = ";".join([
            *TO_CATALOG,
            "11000:CONFIRM",                           # root -> Continue reading (1st row)
            "14000:BACK",                              # back to the root
            "16000:DOWN", "16350:CONFIRM",             # All books (2nd row)
            "19500:QUIT",
        ])
        run_simulator(fs, input_script=script, choice="apply", timeout_s=60)

        caches = fs.list_caches()
        counts = [c for c in caches if "totalBooks" in c]
        assert counts, "the root's section counts were never cached"
        assert counts[0]["totalBooks"] == epub_total, \
            f"All books count {counts[0]['totalBooks']} != {epub_total} EPUBs"
        assert counts[0]["inProgress"] == reading_total, \
            f"Continue reading count {counts[0]['inProgress']} != {reading_total} EPUBs being read"

        listings = listings_by_key(caches, 2, 4)  # (sort, readStatus)
        reading = listings.get(("recently_read", "reading"))
        every = listings.get(("title", ""))
        assert reading, f"Continue reading never listed with readStatus=reading: {sorted(listings)}"
        assert every, f"All books was never listed: {sorted(listings)}"
        assert reading["total"] == reading_total, \
            f"Continue reading total {reading['total']} != {reading_total}"
        assert every["total"] == epub_total, f"All books total {every['total']} != {epub_total}"

        reading_ids = {i["id"] for i in reading["items"]}
        every_ids = {i["id"] for i in every["items"]}
        assert non_epub["audiobook_id"] not in reading_ids | every_ids, \
            f"the audiobook-only {non_epub['audiobook_title']!r} is listed"
        assert non_epub["mixed_id"] in reading_ids, \
            f"the EPUB+audio {non_epub['mixed_title']!r} is missing from Continue reading"


def scenario_catalog_download_naming() -> None:
    """A catalog download lands where the account's KOReader file naming template
    says, folders created on the way, not under the "Title - Author.epub" this firmware
    used to hardcode. The server resolves the template per file and ships it as the
    file's devicePath, so the expected path is asked of the server rather than
    recomputed here: the test proves the firmware honours the answer. The download
    index records the book, read back in the layout docs/file-formats.md documents.

    Two runs on one card. The first queues the book and downloads it behind the listing.
    The second replaces the index with 135 other books, as if the file had been copied
    there: Confirm on the same row takes the copy without downloading it, and the index
    records it after the others."""
    manifest, _ = load_seed()
    sim = sim_device(manifest)

    with sd_card(manifest, download_folder="/Downloads") as fs:
        # A configured download folder: the template's folders hang off it, and
        # neither it nor they exist on this card yet.
        first_book_script = ";".join([
            *TO_ALL_BOOKS,
            "16000:CONFIRM",                              # first book -> download
            "30000:QUIT",
        ])
        output = run_simulator(fs, input_script=first_book_script, choice="apply", timeout_s=90)
        background_download(output)

        # The book that was downloaded is the first row of the listing the browser
        # cached, so the expectation follows the device's own view of the catalog
        # instead of assuming how the server ordered it.
        caches = fs.list_caches()
        listings = book_listings(caches)
        assert listings and listings[0]["items"], f"no book listing was cached: {caches}"
        first = listings[0]["items"][0]
        epub = next(f for f in sim.catalog_book_detail(first["id"])["files"]
                    if f["format"].lower() == "epub")
        device_path = epub["devicePath"]
        assert "/" in device_path, \
            f"the seeded naming pattern should nest the book, got {device_path!r}"

        expected = fs.fs / "Downloads" / device_path
        downloaded = sorted(p.relative_to(fs.fs).as_posix() for p in fs.fs.rglob("*.epub"))
        assert expected.exists(), \
            f"{first['title']!r} did not download to {device_path!r}; EPUBs on the card: {downloaded}"
        assert expected.stat().st_size > 0, "the downloaded file is empty"
        # The legacy flat name must not appear beside it.
        assert downloaded == [f"Downloads/{device_path}"], \
            f"unexpected extra downloads: {downloaded}"
        index = fs.read_download_index()
        assert index == [(first["id"], f"/Downloads/{device_path}", expected.stat().st_size)], \
            f"download index does not record the download: {index}"

        # Second run: the same file, as another app or a copy over USB would leave it at the
        # template's path, unknown to the index (here a full one of other books), so its row
        # is not marked. Confirm finds it through the book's details and opens it rather than
        # downloading it again, and the index records it after the books it already held.
        book_path = f"/Downloads/{device_path}"
        others = [(-1 - i, f"/Downloads/Older/Book {i}.epub", 10) for i in range(135)]
        fs.write_download_index(others, version=2)
        output = run_simulator(fs, input_script=first_book_script, choice="apply", timeout_s=90)
        assert "Downloading file" not in output, "the copy in place downloaded again"
        background_download(output, first["id"])
        assert fs.read_download_index() == others + [
            (first["id"], book_path, expected.stat().st_size)], "the index did not record the copy after the others"


def scenario_catalog_book_actions() -> None:
    """A catalog book's action menu, opened by holding Confirm, and what Confirm does
    once the book is on the device. Four runs on one card, each on the first book of
    All books: the menu's single Download entry downloads it; the on-device menu's
    Re-download replaces it in place, keeping its reading progress; a plain Confirm
    then opens it instead of downloading it again; and the menu's Delete removes it
    along with its cache."""
    manifest, _ = load_seed()
    sim = sim_device(manifest)
    hold_first_book = "16000:CONFIRM:1500"  # past the 1 s threshold: opens the menu
    # The menu logs the FileBrowserAction it returns: without that, a hold that
    # simply downloaded on release (the old behaviour) would pass steps 1 and 2.
    action_download, action_redownload, action_delete = 65, 66, 0  # FileBrowserActionActivity.h
    # A download restarts into a boot of its own, which drops the first script: this one
    # ends that boot.
    after_download = "12000:QUIT"

    with sd_card(manifest, download_folder="/Downloads") as fs:
        # 1. Not on the device: the menu holds Download only, selected by default.
        script = ";".join(TO_ALL_BOOKS + [hold_first_book, "18500:CONFIRM", "26500:QUIT"])
        output = run_simulator(fs, input_script=script, choice="apply", timeout_s=90,
                               after_reboot_script=after_download)
        caches = fs.list_caches()
        listings = book_listings(caches)
        assert listings and listings[0]["items"], f"no book listing was cached: {caches}"
        first = listings[0]["items"][0]
        assert f"Book action {action_download} on book {first['id']}" in output, \
            "holding Confirm did not offer Download from the book's menu"
        epub = next(f for f in sim.catalog_book_detail(first["id"])["files"]
                    if f["format"].lower() == "epub")
        sim_path = f"/Downloads/{epub['devicePath']}"
        book = fs.path(sim_path)
        assert book.exists(), \
            f"the menu's Download did not fetch {first['title']!r} to {sim_path!r}"
        original = book.read_bytes()

        # 2. On the device: Re-download (second entry) replaces the file where it is.
        # Damage it without changing its size (the download index checks the size, so
        # the book stays recognised as on the device), and give it reading progress.
        damaged = bytearray(original)
        damaged[-64:] = bytes(64)
        book.write_bytes(bytes(damaged))
        write_progress_bin(fs.progress_file(sim_path), 3, 2, 10)
        script = ";".join(TO_ALL_BOOKS + [hold_first_book, "18500:DOWN", "18900:CONFIRM", "27000:QUIT"])
        output = run_simulator(fs, input_script=script, choice="apply", timeout_s=90,
                               after_reboot_script=after_download)
        assert f"Book action {action_redownload} on book {first['id']}" in output, \
            "the on-device menu's second entry is not Re-download"
        assert book.read_bytes() == original, "Re-download did not replace the damaged file"
        epubs = sorted(p.relative_to(fs.fs).as_posix() for p in fs.fs.rglob("*.epub*"))
        assert epubs == [sim_path.lstrip("/")], f"Re-download left other files behind: {epubs}"
        kept = read_progress_bin(fs.progress_file(sim_path))
        assert kept and (kept["spine"], kept["page"]) == (3, 2), \
            f"Re-download lost the book's reading progress: {kept}"

        # 3. A plain Confirm opens the on-device book. The catalog persists the path and
        # silent-restarts into the reader; synthetic input does not survive that
        # restart, so the run ends on the timeout.
        script = ";".join(TO_ALL_BOOKS + ["16000:CONFIRM"])
        output = run_simulator(fs, input_script=script, choice="apply", timeout_s=30)
        assert "Downloading file" not in output, "Confirm downloaded an on-device book again"
        state = json.loads((fs.crosspoint / "state.json").read_text())
        assert state.get("openEpubPath") == sim_path, \
            f"Confirm did not open {sim_path!r}: state={state}"
        assert book.read_bytes() == original, "opening the book changed the file"

        # 4. Delete (third entry), then confirm (Cancel is preselected). Boot to home
        # again first: the reader left the book open and on the recent list, which
        # would reshape the home screen the navigation counts on.
        for name in ("state.json", "state.bin", "recent.json", "recent.bin"):
            (fs.crosspoint / name).unlink(missing_ok=True)
        script = ";".join(TO_ALL_BOOKS + [
            hold_first_book, "18500:DOWN", "18850:DOWN", "19200:CONFIRM",
            "21000:DOWN", "21400:CONFIRM",
            "23500:QUIT",
        ])
        output = run_simulator(fs, input_script=script, choice="apply", timeout_s=60)
        assert f"Book action {action_delete} on book {first['id']}" in output, \
            "the on-device menu's third entry is not Delete"
        assert not book.exists(), "Delete left the book on the card"
        assert not fs.epub_cache_dir(sim_path).exists(), "Delete left the book's cache behind"


def scenario_catalog_deep_listing() -> None:
    """Issue #96: a long listing keeps only a window of pages in memory, its rows
    still numbered from the top of the listing. Walks All books down to its fourth
    page with Next presses, downloads the book selected there, then walks back up
    the same listing while the book downloads behind it. Proves that the rows in memory
    never exceed three pages, that the download fetched the book the selection was on, and
    that walking back reloads an earlier page in front of the window from the list cache. Asserted through the firmware's
    per-page log line."""
    manifest, _ = load_seed()
    window_rows = 3 * 20  # BookOrbitCatalogWindow::MAX_PAGES + the page on its way in, of PAGE_SIZE rows

    with sd_card(manifest, download_folder="/Downloads") as fs:
        # 72 Next presses aim at row 72, on page 4. A press that lands while a page
        # loads can be missed, so the assertions follow the book the log names.
        # Then 45 Previous presses walk back past the window's first row while it downloads.
        script = ";".join([
            *TO_ALL_BOOKS,
            *presses(16000, "DOWN", 72, step_ms=400),
            "46000:CONFIRM",                              # the selected book -> download
            *presses(48000, "UP", 45, step_ms=400),
            "70000:QUIT",
        ])
        output = run_simulator(fs, input_script=script, choice="apply", timeout_s=120)

        background_download(output)
        marker = QUEUED_LOG.search(output)
        before, resumed = output[:marker.start()], output[marker.end():]

        loads = [(int(p), source, int(rows), int(start)) for p, source, rows, start in LISTING_PAGE_LOG.findall(output)]
        assert loads, "no listing page load was logged"
        assert max(rows for _, _, rows, _ in loads) <= window_rows, \
            f"more than {window_rows} rows were kept in memory: {loads}"
        browsed = [(p, start) for p, _, _, start in LISTING_PAGE_LOG.findall(before)]
        assert any(int(p) >= 4 for p, _ in browsed), f"browsing never reached page 4: {browsed}"
        assert any(int(start) > 0 for _, start in browsed), f"no page ever left the window: {browsed}"

        # The selected book, found by its row in the listing the device cached.
        pages = sorted((c for c in book_listings(fs.list_caches()) if c["total"] > 60), key=lambda c: c["page"])
        listing = [item for page in pages for item in page["items"]]
        book_id = int(marker.group(1))
        row = next((i for i, item in enumerate(listing) if item["id"] == book_id), None)
        assert row is not None and row >= 60, f"the downloaded book {book_id} is not on page 4 or later (row {row})"

        # The path as the firmware sanitized the server's devicePath (a seeded book can
        # have no author, which leaves an empty folder name the firmware drops).
        landed = re.search(r"Downloading file \d+ -> (\S.*?) \(free=", resumed)
        assert landed and fs.path(landed.group(1)).exists(), "the selected book was not downloaded"

        # The window as Confirm left it, then the pages the walk back loaded.
        start = int(LISTING_PAGE_LOG.findall(before)[-1][3])
        walked_back = [(int(p), int(rows), int(start_row))
                       for p, _, rows, start_row in LISTING_PAGE_LOG.findall(resumed)]
        assert any(start_row < start for _, _, start_row in walked_back), \
            f"walking back never put an earlier page in front of the window: {walked_back}"


def scenario_catalog_sort_filter() -> None:
    """All books is sorted by date added (Left), its direction flipped (Left, then the
    picker's first row) and filtered to the books being read (Right), the way the
    Library sorts on a button-only device. Each change refetches the listing with the
    server doing the work, so the rows must be the server's own answer to the same
    query. The first book of the result is then downloaded, and the listing stays as
    it is while the book downloads behind it.
    Sorted by date because the seeded books carry no title, author or series
    metadata, which leaves those orders to the book id both ways."""
    manifest, _ = load_seed()
    server = sim_device(manifest)
    newest = [i["id"] for i in server.catalog_page(format="epub", sort="recently_added")["items"]]
    oldest = [i["id"] for i in server.catalog_page(format="epub", sort="recently_added", order="asc")["items"]]
    reading = server.catalog_page(format="epub", sort="recently_added", order="asc", readStatus="reading")
    reading_ids = [i["id"] for i in reading["items"]]
    all_total = server.catalog_page(size=1, format="epub")["total"]
    # Guards on the fixture itself: an order or a filter that changes nothing proves nothing.
    assert newest != oldest, "flipping the date order changed nothing"
    assert 1 < reading["total"] < min(all_total, 20), \
        f"the reading books do not narrow All books to less than a page: {reading['total']}"

    with sd_card(manifest, download_folder="/Downloads") as fs:
        script = ";".join([
            *TO_ALL_BOOKS,
            "16500:LEFT",                                 # sort picker, on Title
            "17000:UP", "17400:CONFIRM",                  # -> Date Added, newest first
            "20500:LEFT",                                 # sort picker, on Date Added
            "21000:UP", "21400:UP", "21800:CONFIRM",      # past List View -> the direction row
            "24500:RIGHT",                                # filter picker, on All
            "25000:DOWN", "25400:DOWN", "25800:CONFIRM",  # -> Reading
            "29000:CONFIRM",                              # the first book -> download
            "45000:QUIT",
        ])
        output = run_simulator(fs, input_script=script, choice="apply", timeout_s=90)

        listings = listings_by_key(fs.list_caches(), 2, 5)  # (sort, readStatus, order)
        expected = {
            ("recently_added", "", ""): newest,
            ("recently_added", "", "asc"): oldest,
            ("recently_added", "reading", "asc"): reading_ids,
        }
        for key, ids in expected.items():
            assert key in listings, f"never listed sort={key[0]} readStatus={key[1]!r} order={key[2]!r}: {sorted(listings)}"
            assert [i["id"] for i in listings[key]["items"]] == ids, f"the {key} listing is not the server's"
        assert listings[("recently_added", "reading", "asc")]["total"] == reading["total"], \
            "the filtered listing's total is not the server's"

        background_download(output, reading_ids[0])
        queued = QUEUED_LOG.search(output)
        assert not LISTING_PAGE_LOG.search(output[queued.end():]), \
            "the filtered listing was fetched again after the download was queued"


WANT_TO_READ_BOOKS = (60, 61)  # library indices outside every seeded range


def scenario_catalog_sections_and_shelf() -> None:
    """The trimmed root and the data behind the catalog's list sections and its Want to
    Read shelf. The root holds only Continue Reading, All Books, Series and Authors of
    the server's sections, All Books second, and the Want to Read row fifth. All books
    (sorted by title) keeps, with its first page, where each letter starts, as the server
    ranks it. Two books marked want to read put a Want to Read row after the server's
    sections, which lists the server's own shelf. The headings themselves are drawn from
    this data and are checked on screen, not here."""
    manifest, books = load_seed()
    server = sim_device(manifest)
    # Searching finds nothing by a filename stem, which is all the seeded books are titled.
    listed = [item for page in (1, 2)
              for item in server.catalog_page(page=page, size=100, format="epub", sort="recently_added")["items"]]
    by_title = {item["title"]: item["id"] for item in listed}
    marked = []
    for index in WANT_TO_READ_BOOKS:
        title = Path(books[index]["file"]).stem
        assert title in by_title, f"seeded book {title!r} not found on the server"
        server.set_read_status(by_title[title], "want_to_read")
        marked.append(by_title[title])
    letters = server.catalog_page(format="epub", sort="title", buckets="true", size=1)["buckets"]
    shelf_ids = want_to_read_epubs(server)
    assert set(marked) <= set(shelf_ids), f"the marked books are not on the shelf: {shelf_ids}"

    with sd_card(manifest) as fs:  # no open book: boots to home
        script = ";".join([
            *TO_CATALOG,
            "13000:DOWN", "13400:CONFIRM",                # root -> All books (2nd row)
            "16500:BACK",
            *presses(18500, "DOWN", 4), "20000:CONFIRM",  # root -> Want to Read (5th row)
            "23500:QUIT",
        ])
        run_simulator(fs, input_script=script, choice="apply", timeout_s=60)

        caches = fs.list_caches()
        roots = [c for c in caches if "sections" in c]
        assert roots and [s["id"] for s in roots[0]["sections"]] == ROOT_SECTIONS, \
            f"the root is not Continue Reading, All Books, Series, Authors: {roots}"
        counts = [c for c in caches if "totalBooks" in c]
        assert counts and counts[0]["wantToRead"] == len(shelf_ids), \
            f"Want to Read count {counts and counts[0].get('wantToRead')} != {len(shelf_ids)} shelved EPUBs"
        listings = listings_by_key(caches, 1, 6)  # (page, sort, readStatus, order, shelf)
        by_title = listings.get(("1", "title", "", "", ""))
        assert by_title, f"All books was never listed: {sorted(listings)}"
        assert [[b["key"], b["index"]] for b in letters] == by_title.get("letters"), \
            f"letters {by_title.get('letters')} != the server's {letters}"
        listed = listings.get(("1", "", "", "", "want-to-read"))
        assert listed, f"the Want to Read shelf was never listed: {sorted(listings)}"
        assert [i["id"] for i in listed["items"]] == shelf_ids, \
            f"shelf {[i['id'] for i in listed['items']]} != the server's {shelf_ids}"
