# Little Library

Little Library is a personal build of [CrossInk-Bookorbit](https://github.com/agosez/CrossInk-Bookorbit) for one Xteink X4 Classic. The reader shows **Little Library** with an open-book logo on its boot and plain sleep screens, its web page answers at **http://library.local/**, and routers list it as **LittleLibrary-&lt;MAC&gt;**. The hotspot is still called `CrossPoint-Reader`. The notes below come from CrossInk-Bookorbit and still apply.

**Wi-Fi at Home** (Settings → System, on by default): outside a book the reader joins your saved Wi-Fi in the background and shows a Wi-Fi icon next to the battery. While it shows, the web page, the Calibre plugin and WebDAV answer at http://library.local/, and screens that need Wi-Fi start straight away. It turns off in a book, in sleep, and after 10 minutes without a button press. File Transfer drops Join a Network and Calibre Wireless while it is on, shows OPDS Browser only once a server is saved, and no longer lists the Sync Server rows.

**Set Up Wi-Fi from Phone** (top of every Wi-Fi network list, and in File Transfer): the reader shows a QR code; scan it with your phone to join the reader, pick your Wi-Fi on the page that opens, and paste or type its password there instead of on the reader. An Android Wi-Fi share QR screenshot fills in both.

**Reading extras**: a **Previously…** card when you come back to a book after a few days (Settings → Reader → Recap After Time Away), a **Peek Page** you pin from the reader menu's Location tab and open with one press of the power button, and **Sleep at Chapter End** in the menu's More tab. See the [reader features guide](docs/reader-features.md#previously-recap).

**Dashboard sleep screen** (Settings → Display → Sleep Screen → Dashboard): asleep inside a book it shows the last lines of the page you were on under the chapter name; asleep outside a book it lists your three latest books in rows, with their covers, chapters, time read and progress.

**Dictionary and My Words**: put a StarDict dictionary in a `dictionaries` folder on the SD card and **Look Up Word** appears in the reader menu. Every word it finds is saved with the start of its definition, and **My Words** (from the **Words looked up** Home widget) lists them all, newest first, readable even without the dictionary on the card. See the [Dictionary guide](docs/dictionary.md#my-words).

**Device PIN, Search and Battery Use**: an optional 4-digit PIN on every wake (Settings → System → Device → Device PIN; delete `.crosspoint/device_pin.bin` from a computer if you forget it), a Search button on the BookOrbit Home that searches the whole Library by title, author or series, and a Battery Use page showing the drain asleep, awake and per sleep sync.

> **This is a personal fork of [CrossInk](https://github.com/uxjulia/CrossInk)** that adds [BookOrbit](https://github.com/bookorbit/bookorbit) integration — two-way sync of reading progress, highlights and dog-ears (BookOrbit's bookmarks), and a catalog browser for downloading books straight from your own server — plus a working clock on hardware that has no clock chip.

Everything else — fonts, themes, reader features, reading stats, controls, the web server — comes from CrossInk unchanged, with one exception: KOReader Sync is removed to make room (see below). See the [upstream README](https://github.com/uxjulia/CrossInk#readme) for those, and the [docs](./docs/) folder in this repository for the detailed guides.

**Note**: this repository publishes firmware for the **Xteink X4 Classic only**, one numbered build for every change. The code still builds for the Xteink X3, X4 and X4 Pro, the Seeed reTerminal Sticky, the BOOX Picco and the EEGO Reader A4, and CI checks that it does, but no releases are made for them.

---

## What's different in this fork

- **BookOrbit progress sync** — sync your reading position with a self-hosted BookOrbit server.
- **BookOrbit highlight and dog-ear sync** — two-way: what you highlight or dog-ear on the device appears in the web reader at its exact place in the text, what you add on the web lands in the book, and deletions propagate both ways.
- **BookOrbit Home** — the only Home theme (the other Home themes and the UI Theme setting are removed): Home as pages of tiles modeled on BookOrbit's dashboard: the current book, streak, week and yearly goal, the catalog's shelves with their covers, and a year of reading. Every page can be rearranged, on the device or from the web portal, with forty-two widgets and layouts of your own. Opening it never waits on the network: a sync keeps it up to date, and without an account it runs on your own numbers.
- **BookOrbit catalog browser** — browse your server's library on the device and download EPUBs over WiFi: Continue Reading, All Books, Series, Authors and Want to Read.
- **Reading statistics pushed to BookOrbit** — your reading time, streaks and pace on the server's dashboard, fed by the pages you turn on the device.
- **Speed work on the X4 Classic** — while you look at a page the reader draws the next and the previous page completely, across chapters too, so a turn only has to show a finished page; it lays out the next three chapters ahead, runs its text and layout code built for speed, keeps the letters it drew across sleep, gets new downloads and Home covers ready during the sleep sync, and joins Wi-Fi on the channel it used last. **Performance Mode** (Settings → System, on by default) keeps the processor at full speed between button presses.
- **Instant Wake** — for an hour after it goes to sleep (Settings → System → Device → Instant Wake: Off, or 15 to 180 minutes), the reader waits in light sleep and a Power press wakes it in about a second; after that the sleep finishes as before, sync and all.
- **Update popup** — every sleep sync checks quietly for a newer build of this firmware, and Home offers it once in a small popup: Download installs it, Later waits for the next one.
- **Rate this book** — the end-of-book screen and the Library's book menu rate a book from half a star to five stars, in half steps; the rating goes to BookOrbit with the next sleep sync, a book already rated there shows its stars, and the lists show every book's five stars, filled to its rating.
- **Dog-ears** — this firmware's name for bookmarks, everywhere on the reader: a dog-eared page shows a folded corner, holding Confirm folds or unfolds it, and the reader menu jumps to the next or previous dog-ear.
- **My Words** — every word looked up in the dictionary is kept with the start of its definition, its book and the date; the Words looked up Home widget opens the full list.
- **Search Book** — find a word or phrase anywhere in the EPUB you are reading, from the reader menu: a list of matches with the text around each, the page opens with the words boxed, and Next / Previous Match step through them.
- **A working clock on the X4** — the status-bar clock, which upstream can only show on hardware that has a clock chip, plus an opt-in mode that keeps the time running through sleep.
- **KOReader Sync is removed** — CrossInk v2.0.0 renamed it Sync Server and added reading-stats and clippings sync to it; its screens, settings, shortcut and sync actions (Sync Book, Sync Folder, Sync Books) are gone. The X3/X4 firmware gets a 6.5 MB partition, and this fork's BookOrbit layer plus CrossInk's own growth stopped fitting in it; dropping the second sync provider is what buys the room. Credentials already saved on the SD card are left alone: an account set up before the removal keeps the sync actions, but cannot be changed on the device.
- **No OPDS browser on the X3 and X4** — CrossInk v2.0.0's later changes no longer fit in that same partition alongside BookOrbit, so the X3/X4 firmware leaves out the OPDS browser, its settings and its web settings section; the BookOrbit catalog covers the same need. Saved OPDS servers stay on the SD card. The X4 Pro, X4 Classic, Sticky, Picco and EEGO A4 keep OPDS.

BookOrbit exposes a KOReader-compatible sync API, so this fork talks to it the same way the official BookOrbit KOReader plugin does. Your BookOrbit server must be recent enough to serve the KOReader plugin endpoints under `{server}/api/v1/koreader` — including `plugin/catalog/*` for the catalog browser and `plugin/annotations/*` / `plugin/bookmarks/*` for highlight and bookmark sync (servers without those are detected, and the missing steps are simply skipped).

---

## BookOrbit Home

![The BookOrbit Home theme's four default pages on an Xteink X4 Classic: Home with the current book, its stats, the other books being read and its series; BookOrbit with the sync and update tiles, the Just downloaded and Discover shelves and the downloads; My year with a year of reading, reading moments, the streak, the books finished and read most, this month and the days read; My books with the highlight of the day, a pick, the words looked up, the card, the ratings and the books gathering dust](docs/images/bookorbit-home/overview.png)

Home is four pages of tiles modeled on BookOrbit's own dashboard, each about one thing:

- **Home** — the book you are reading, with its chapter, progress and time left (Confirm resumes it), its Book stats beside the other books you are reading, its series, when you will finish it, its dog-ears and today's reading.
- **BookOrbit** — what the server brings: the sync tile, the reader's update, the Just downloaded and Discover shelves (a book not on the card yet downloads from its cover, and Home comes back once it is done), and what Download Missing Books did.
- **My year** — a year of reading, one square a day, the times of day and days of the week you read, your streak, the books finished this year, the books read most and this month's reading.
- **My books** — the highlight of the day in a big box, a book picked for you, the words you looked up, what is on the card, your ratings and the books gathering dust.

The Library and Statistics pages of the first releases are still offered by **Add a page**.

Left and Right turn pages, Up and Down move between tiles; on touch devices, swipe between pages and tap a tile. Opening Home never waits on the network: Sync on Sleep or the BookOrbit tile bring the server's numbers, reading done on the device counts straight away, and without an account it runs on your own numbers.

### Making it yours

![On the reader: a customised Weekend page whose first row holds a 1×1, a 2×1 and a 1×1; Menu → Customize with every page action; and that layout being drawn tile by tile](docs/images/bookorbit-home/customize.png)

**Menu → Customize** changes the page on screen:

- **Edit this page** — pick one of fifteen layouts, or one of your own, and the widget of each slot. All forty-two widgets fit every size, from 1×1 to 4×2, and a bigger tile shows more.
- **Shelves** — a shelf lists Discover, Recently added, Want to Read, or one of your collections or SmartScopes.
- **Pages** — add, name, move and delete pages, up to five.
- **Layouts** — draw up to five of your own, tile by tile on the 4 × 6 grid.
- **Restore the default pages** — brings back the four default pages: Home, BookOrbit, My year and My books.

![The web portal's Home Screen tab: page tabs, the layouts drawn to choose from, a list per slot, and the reader's own preview of the page](docs/images/bookorbit-home/portal.png)

The web portal's **Home Screen** tab (http://library.local/ whenever the Wi-Fi icon shows next to the battery) does the same from a computer or phone. The reader draws a preview of the page, with its own data, as you go.

The [BookOrbit Home guide](docs/bookorbit-home.md) walks through every step, the layouts and the widgets.

_Screenshots taken in the simulator, with invented books, covers and reading data._

---

## Setting up your BookOrbit account

### On your BookOrbit server

The device signs in with your account's **KOReader sync credentials**, not your BookOrbit web login. Create them once, in **Settings → Devices & Sync → KOReader**, with **Create credentials** — each BookOrbit account has a single set, shared by all of its readers. Once they exist, the page's **Setup** panel shows the **Sync server URL**:

![The KOReader Sync page of BookOrbit's settings, with the Sync server URL in its Setup panel](docs/images/bookorbit/koreader.png)

That URL is what the device asks for below. The preconfigured plugin offered on the same page is for actual KOReader devices — CrossInk needs only the URL and the credentials.

### On the device

1. Go to **Settings → System → BookOrbit Sync**.
2. Fill in **Username** and **Password** — the KOReader sync credentials created above — and **Server URL**, the Sync server URL shown on the same page. The URL accepts a bare hostname (`books.example.com`); `https://` is assumed, and a pasted `/api/v1` or `/api/v1/koreader` suffix is stripped for you.
3. Choose **Authenticate**. The device connects to WiFi and validates the credentials against your server. You should see _Successfully authenticated!_

Credentials live on the SD card in `/.crosspoint/bookorbit.json`, obfuscated with the device's hardware MAC — the same scheme CrossInk uses for KOReader credentials.

### Behind Cloudflare Access

If your server is published through a Cloudflare tunnel with an Access policy in front of it, Cloudflare stops the device's requests before they reach BookOrbit. Give the device a [service token](https://developers.cloudflare.com/cloudflare-one/access-controls/service-credentials/service-tokens/) to let it through:

1. In Cloudflare Zero Trust, create a service token and allow it on your BookOrbit application with a policy whose action is **Service Auth**.
2. On the device, start **File Transfer** and open `http://<device-ip>/settings` in a browser.
3. Under **BookOrbit Sync**, fill in **Cloudflare Access Client ID** and **Cloudflare Access Client Secret**, then save. The secret is never shown back; emptying the Client ID removes the token from the device.

The device then presents the token with every BookOrbit request, as the `CF-Access-Client-Id` and `CF-Access-Client-Secret` headers. It does so only when the server URL is `https://`.

> Give the reader a service token of its own, allowed on BookOrbit only. Its secret is kept on the SD card the way your password is — obfuscated, not encrypted — and the device does not verify the server's certificate. A token that opens nothing else can be revoked without touching the rest of your setup.

## Syncing reading progress

Open a book, then **Menu → Dog-ears tab → BookOrbit Sync**. The device compares the position stored on the server with your local one — chapter, page, percentage and the device name that last uploaded — and offers two choices:

- **Apply remote progress** — jump to the position from your other reader.
- **Upload local progress** — publish your current position to the server.

The option matching the furthest-read position is preselected. If the server has no progress for the book yet, you are offered a straight upload.

### Smart sync

**Settings → System → BookOrbit Sync → Sync Behavior** chooses what a sync does with that screen. **Ask every time**, the default, always shows it. **Smart sync** resolves the clear cases on its own and only asks when asking is genuinely useful:

- If the server is further ahead _and_ has moved since this device last synced the book, the server position is applied and you are back in the book.
- If your local position is further ahead _and_ the server has not moved since this device last synced, your position is uploaded — the screen flashes "Upload successful" and returns on its own.
- Equal positions just say "Already synced" and return.

Anything else still shows the choice screen: the first sync of a book on a device, a server that reports no dates, and above all a genuine conflict — both sides having moved since your last sync, which is exactly the case a human should arbitrate.

A newer date on the server is not enough to say it has moved, because BookOrbit's web reader saves the position a book opens at: opening the book there and closing it gives the server's position a new date without anyone having read a page. What the web reader saves is the start of its own page, so a server position found in the chapter your device last synced in, at or before the page it synced, counts as not having moved, and your further position is still uploaded. A server position further on means someone read elsewhere. One in an earlier chapter means someone went back on purpose, which is also how BookOrbit hands out a progress reset, and it is never overwritten without asking.

Each device remembers its last sync of each book (the server's date and the position both sides were left at) in a small file next to the book's cache, and every sync updates it whichever mode is active, so the history smart sync relies on is already in place when you enable it. A book last synced with v1.6.1+bookorbit.1 or earlier has the date only, and goes by it until its next sync settles the progress.

BookOrbit identifies books by the binary partial-MD5 hash of the EPUB file (the same "Binary" matching KOReader offers), so the **same EPUB file** has to be present on both readers for positions to pair up. A book downloaded from your BookOrbit catalog is the exact file your server knows about, so it matches automatically.

### Syncing without opening the menu

**Settings → Controls** lets you bind _BookOrbit Sync_ to the power button (short or long press) or to a long press on Menu or Back. The action also works outside the reader: it syncs the book you last had open, or opens the BookOrbit settings if no account is configured yet.

### Syncing when the device goes to sleep

Turn on **Settings → System → BookOrbit Sync → Sync on Sleep** and the device syncs the book you last had open every time it goes to sleep, whether from the power button, the sleep timer or a Quick Lock timeout. The sleep screen goes up first. The device then joins a saved Wi-Fi network (the last one used first, then every saved network in range, that one included), runs a full sync behind that screen, what you read first, draws the sleep screen again and finishes going to sleep. Nothing else is shown. The second refresh is there because the sleep screen loses some contrast while the sync runs behind it; a Quick Resume screen comes back in plain black and white, without the smoothed text the reader draws.

- **Waking the device cancels the sync.** Press Power the way you would to wake it. The sync stops at its next step and the device wakes as usual. Whatever the sync had already sent is kept, and the rest follows on the next sync.
- **Progress follows the Smart sync rules**, whatever **Sync Behavior** says, because nobody is there to answer the choice screen. When those rules cannot decide (the first sync of a book on this device, or both sides having moved), **the newest save wins**: the reader remembers when you last moved each book's position and compares that with the time of BookOrbit's save. A book never synced before goes to the further position when one of the two times is not known. Opening a book in BookOrbit's web reader re-dates its position without reading anything, and never pulls the reader back. Highlights, bookmarks and reading sessions sync either way.
- **Your other recent books come along** on the X4 Classic: after the open book, up to 10 of the books on Home have their positions brought up to date the same way, and a book read on the device since its last sync also sends its reading time, highlights and dog-ears. Then the BookOrbit Home refreshes. A book whose position did not move on either side since the last sync is skipped without being opened.
- **Download Missing Books** (**Settings → System → BookOrbit Sync**, off by default) then downloads every book of your BookOrbit library that is not on the card, newest first, into the folders BookOrbit names. It stops when the card would drop below 512 MB free, the battery is under 15% without a charger, memory runs low or you wake the reader, and carries on at the next sleep. It runs after the card scan, so books you copied over USB are not downloaded twice. A book you delete stays deleted: the reader remembers every book it has seen on the card, and turning the setting off and on forgets that. The BookOrbit Home's **Just downloaded** shelf shows up to 8 of the books it brought in, the ones most recently added to BookOrbit first.
- **Sync While Asleep** (**Settings → System → BookOrbit Sync**, X4 Classic, every 4 hours by default): after a sleep sync the device wakes itself behind the sleep screen every few hours, runs the sleep sync again and goes back to sleep, so books added to BookOrbit come down while it lies asleep. Choose Off, or every 2, 4, 8, 12 or 24 hours. It stops waking itself while the battery is under 20% with no charger. A sync that found no Wi-Fi network, or no server, is tried again once after 15 minutes.
- **Last Sleep Sync** (same page, X4 Classic) shows when the last sleep sync ran and how it went: Done, No Wi-Fi, Server not reached, or Woken too soon (you woke the device before your open book was sent).
- **It is skipped** when no Wi-Fi network is saved, when the battery is below 10% with no charger connected.

With **Wi-Fi at Home** connected, opening a book first asks BookOrbit for its position and opens at the server's when that save is the newer one. Wi-Fi then turns off for reading. Your own newer position goes up with the next sleep sync.

Each sync keeps Wi-Fi on for a few seconds, and longer when no saved network answers, so the option is off by default.

## Syncing highlights and dog-ears

Every BookOrbit sync of a book also exchanges its highlights and dog-ears (which
BookOrbit calls bookmarks) with the server, in both directions:

- **Highlights** made on the device appear in BookOrbit's web reader at their exact
  position in the text, with the book's exact wording; highlights created in the web
  reader come down and are drawn in the book. Deleting one on either side removes it
  from the other at the next sync.
- **Dog-ears** work the same way: a page dog-eared on the device shows up in the web
  reader as a bookmark, and a bookmark placed on the web lands in the book as a dog-ear — on the right page when
  the device has already read that chapter, at the chapter start otherwise, refined the
  first time you jump to it.

Nothing to enable: if an account is configured, both ride along with every sync, and
the sync screen reports what each exchange did: highlights received from the server
and sent to it, each counted as added and deleted ("Received: 1 added, 0 removed"). Book matching is the same binary hash as progress sync, so the same EPUB
file has to be on both sides.

Details worth knowing:

- Highlights travel 8 per request — this hardware bounds what fits beside an open TLS
  connection — and a sync sends as many requests as the backlog needs, both ways: one
  sync sends every new highlight and brings down every one added on the web.
- Highlights and dog-ears made before this feature existed gain their sync identity
  progressively as you read, one chapter per visit, and start syncing from there.
- A highlight's stored text is capped at 4 KB; an extremely long web highlight is drawn
  up to where that cap cuts its text.
- The device draws every highlight the same way. Notes, colors and styles added on the
  web stay on the server, and a highlight that came from the server is never sent back.
- BookOrbit 3.5.0 tracks highlights per book file rather than per device, so after the
  server is upgraded, the first sync of each book receives back every highlight it
  already had. They are recognized and nothing is duplicated.
- With BookOrbit 3.5.0 or later, a book that lost all its highlights or dog-ears on the
  device (a wiped card, say) gets them back from the server at its next sync.

## Reading statistics

Every BookOrbit sync of a book also uploads the reading it has recorded since the last
one: one event per page you read, with when you started it and how long you stayed on it.
That is what the official BookOrbit KOReader plugin sends too, so the server's reading
time, streaks, pace and reading-DNA views fill in the same way. It is one-way — BookOrbit
has no API to read per-book stats back, so the device's own all-time totals are unaffected
and keep working offline. What the reader does read back is BookOrbit's minutes per day,
streak and yearly goal (with the BookOrbit Home refresh): Home's statistics tiles and the
**Last 12 Months** page of Reading Stats show those, so they count reading on every device
and on the website. The **This Device** page ("This Reader, All Time") counts only this
reader.

Nothing to enable: if an account is configured, the events ride along with each sync. They
are queued per book on the SD card in the meantime, so nothing is lost if you read offline
for a week.

### How faithful the timestamps are

**On the X3 this section does not apply**: it has a clock chip, so every page event is
stamped with the real time and lands exactly where it belongs.

The X4 has no clock chip. Its clock stops whenever the device sleeps, and the firmware can
only put it back to the last time it knew about at wake — so a page read at 20:00 can be
recorded as if it happened at 08:20. Rather than upload that, the device records which
_clock timeline_ each event belongs to and fixes the timestamps at upload time, using the
error each sync measures against NTP. Two cases:

- **With Settings → System → Device → Keep Clock While Asleep on**, the clock never stops,
  so the only error is the oscillator's drift — a couple of minutes per 12 h. Each sync
  measures that drift and spreads it across the events in proportion to when they
  happened, so sessions land within seconds of reality. Nothing to think about. Note that
  the drift is only corrected in the _uploaded stats_: the clock **shown** on screen stays
  a minute or two off until the next WiFi connection resets it.
- **With the option off**, accuracy depends on you syncing at least once per run — a run
  being everything between two sleeps. A sync anchors the run's whole timeline, so every
  session it uploads is placed correctly, including the ones read before it in that run.

The friction points of leaving the option off:

- **A run with no sync in it keeps a wrong timestamp for good.** Its sessions are dated
  from the last time the device knew, which is where the _previous_ run ended — so they
  pile up right after it. Read in the morning, sleep, read in the evening and sync only
  then, and the morning session is the one that lands wrong, possibly on the previous day.
  That is a real cost on the server side: BookOrbit's streaks and daily charts key off the
  date, so a misdated session breaks a streak that you did not actually break.
- **The order and the pacing are always right, only the anchor moves.** Gaps between pages
  within a run are measured by a timer that keeps running, so a shifted block stays
  internally exact — a session never appears to last longer or shorter than it did.
- **It gets worse with each sleep, not with time.** Three runs without a sync means three
  blocks stacked onto the same anchor, not a gradual smear.
- **The cheap mitigation is a button.** Bind _BookOrbit Sync_ to the power button under
  **Settings → Controls** and press it when you put the book down; one sync per run is all
  the accuracy needs. It is also what drains the queue, so it costs nothing extra.
  **Sync on Sleep** does the same every time the device sleeps, with no button to press.
- **A flat battery or a firmware flash loses the clock entirely.** The sessions queued
  before that still upload correctly as long as a sync happens in the same run, because
  they are placed relative to that sync rather than by absolute time.

## Browsing and downloading from the catalog

Reach the catalog from **Settings → System → BookOrbit Sync → Browse Catalog**, or from the **BookOrbit** entry in the home menu (it appears once an account is configured).

The root list contains:

| Entry                             | What it shows                                                                                            |
| --------------------------------- | -------------------------------------------------------------------------------------------------------- |
| Continue Reading / All Books      | Your server's own sections                                                                               |
| **Series** / **Authors**          | Paged lists with a book count per entry; pick one to see its books (series are listed in series order) |
| **Want to Read**                  | The books you most recently marked as want to read, when your server offers that shelf                  |

That is the whole root, in that order. To search your library, use the search button on the BookOrbit Home; Home's shelves still show your collections and SmartScopes. Opening the catalog no longer counts the books on the card.

In a server book list, **Confirm** downloads the book into the download folder configured in the BookOrbit settings (the SD card root by default). On the X4 Classic the download runs in the background while you keep browsing: the book's row shows its percentage, and up to 8 books can wait their turn. Leaving the catalog or opening a book before they finish shows **Finishing downloads** until they do, and **Back** there cancels them. On the X3 and X4 the download has a screen of its own, and **Back** cancels it. A download that gets interrupted resumes automatically on retry. Books already present on the device are marked with a dot at the end of the line, so you can tell at a glance what is worth downloading.

The file is named by **your server's KOReader file naming template** — BookOrbit's _Settings → Koreader → File Naming_, the same template its own KOReader plugin follows — so a book can land inside a series folder, for instance. BookOrbit resolves the template and tells the device where the file belongs; a per-device override set on the server is honoured too, and any folder it asks for is created under your download folder. If your account has no template, BookOrbit's default applies, which files books under `Series/` and `Standalone/`. Books downloaded before this behaviour existed are left where they are.

A book that reached the card some other way, sent by another app or copied over USB, has no dot even when it sits exactly where the template files it: only a book's details say where that is. Confirm finds it there, and when the file has the size of your library's, opens it instead of downloading it again (on the X4 Classic, marks it with its dot) and marks it from then on.

At the end of a book that belongs to a series, the end screen's first row is **Next in series: _title_** when the next book is on the card, and opens it. When it is not, **Get the next in series from BookOrbit** lists the series on your server, downloads the book numbered after the one you finished and opens it, or tells you the series has nothing after it.

A server book list (a root section, or the books of a series or author) can be sorted and filtered, as the Library is sorted:

- **Sort** — date added, title, author (by last name), recently read or series. The first row of the picker flips the direction (A-Z or Z-A); a newly picked order starts in its natural direction, newest first for dates.
- **Filter** — all books, or only those that are unread, being read or finished on your BookOrbit account. The header then names the filter, and its count is the number of matching books.

On the X3 and X4, **Left** opens Sort and **Right** opens Filter while **Up** and **Down** move through the list, as in the Library. On touch devices, the two buttons at the right of the header open them. Your server does the sorting and filtering, so a long list keeps paging exactly. The choice applies to the list you are in; opening a section again shows it in its own order.

When the Library's **List View** is **Expanded**, a book list is split into sections the way the Library splits its own: by first letter when sorted by title or author (where your server ranks it, by the author's last name), by day when sorted by date added, and by series when sorted by series. The second row of the Sort picker switches the List View between Expanded and Compact without leaving the catalog; it is the Library's setting, so the Library follows.

**Want to Read** lists the books you most recently marked as want to read in BookOrbit: the shelf BookOrbit's own KOReader plugin shows, a dozen books at most, in the order you marked them. It appears after the server's sections when your server offers that shelf. BookOrbit's catalog cannot filter a whole list by that status, so it is a shelf rather than a filter choice.

On the X3 and X4, the reader restarts briefly before it opens the catalog and before each download, so the secure connection gets the memory it needs; leaving the catalog restarts it once more. A long listing keeps only the pages around the one on screen in memory and reloads the others from the SD card as you scroll back.

> If the catalog reports _"BookOrbit sent an unexpected reply"_, the server answered but not with the catalog API — usually a BookOrbit version without the KOReader catalog endpoints, a wrong server URL, or a reverse proxy/SSO layer intercepting `/api/v1/koreader/plugin/*`.

---

## Clock on devices without a clock chip

The X4 has no battery-backed RTC, so upstream's status-bar clock never appeared on it and
its settings were hidden. Here the clock reads the device's system clock instead, which is
refreshed from NTP on every WiFi connection.

To turn it on, open **Settings → Display → Status Bar** and put `Clock` in the left, center
or right position; to see it while reading, add it to a reader bar under **Settings →
Reader → Status Bars**. `Date` works the same way. Then set **Settings → System → Device →
Clock UTC Offset** and **Clock Format**. The time appears once the device has been connected
to WiFi at least once — before that there is nothing to display. A clock you had turned on
with the former **Hide Clock** setting is carried over.

### Keeping the time through sleep, and what it costs

By default the device releases its own power latch when it sleeps, which cuts power to
everything including the timer that counts wall-clock time. The time is therefore lost at
every sleep and only comes back at the next WiFi connection. **Settings → System → Device
→ Keep Clock While Asleep** skips that release, so the board stays powered, the processor
enters a genuine deep sleep, and the clock keeps running.

It is off by default because it trades standby battery life for an almost always-correct clock (time will drift when device is not connected to WiFi for a long time).
Before leaving it on, know that:

- **the device no longer powers off completely when it sleeps.** It keeps drawing a small
  current, so it will slowly discharge in a drawer instead of sitting indefinitely.
- **the cost has only been spot-checked.** On an X4, twelve hours of sleep with the setting
  enabled cost about 5% of battery, which extrapolates to roughly ten days of standby.
  Over the same twelve hours the clock drifted two to three minutes, since it runs on an
  internal RC oscillator rather than a crystal; the next WiFi connection resets it. Treat
  both as one measurement rather than a specification, and watch your own battery over a
  few days before relying on it.

Turning the setting back off restores the stock behaviour exactly.

It also decides how faithful your uploaded reading-session timestamps are — see
[Reading statistics](#reading-statistics), which is the main reason to leave it on.

---

## Installation

Download the `firmware-*.bin` for your device from **this repository's** [releases page](https://github.com/Ashaduzz/CrossInk-Bookorbit-custom/releases) — not upstream's, which does not include BookOrbit support. CrossInk's own web installer only offers upstream builds, so flash the file as a custom firmware with the [CrossPoint flash tools](https://crosspointreader.com/#flash-tools), from the command line, or from the SD card — [Installation](./docs/installation.md) walks through each path, including USB-locked devices and reverting to upstream CrossInk.

Once this firmware is installed, **Settings → System → Check for Updates** resolves against this repository's releases, so later versions arrive over the air. Every merge to `main` publishes a numbered X4 Classic build (`v<version>.build.N`, `.github/workflows/personal-release.yml`), and the reader installs one only when its build number is higher than its own. Devices running upstream CrossInk will not see these releases: the first install has to be done by USB or SD card. Picco is the exception: it has no over-the-air or SD card update, so every version goes through the USB steps in [Installation](./docs/installation.md#boox-picco), which keep its factory recovery software.

### Languages

Since CrossInk v2.0.0 only English is built into the firmware. This fork publishes its own language packs, translated in full including the BookOrbit screens: choose **Settings → System → Device → Download Languages**, connect to Wi-Fi and pick a language, and the reader installs it and restarts to Home. After updating from an earlier version, What's New offers to download the language you were using. Without Wi-Fi, take `crossink-languages-<version>.zip` from the same release as the firmware, copy its `.crossink` folder to the root of the SD card, then pick the language in **Settings → System → Device → Language**. Upstream's packs do not fit this fork: they lack its screens.

## Development

```sh
pio run -e default --target upload   # X3/X4 build, flashed over USB-C; see platformio.ini for the other devices
```

See [Getting Started](./docs/development/getting-started.md) for prerequisites and validation commands, and [Testing and Debugging](./docs/development/testing-debugging.md) for serial logging and static analysis. `AGENTS.md` holds the repository's engineering conventions.

## Documentation

- [User Guide](./docs/user-guide.md) and [Reader Features](./docs/reader-features.md)
- [Dictionary](./docs/dictionary.md) — looking up words, saved definitions and My Words
- [BookOrbit Home](./docs/bookorbit-home.md) — the Home screen's pages, layouts and widgets, on the device and from the web portal
- [Controls](./docs/controls.md) — full button action list
- [Installation](./docs/installation.md)
- [Data Cache](./docs/data-cache.md) and [File Formats](./docs/file-formats.md)
- [Common issues](./docs/troubleshooting.md)
