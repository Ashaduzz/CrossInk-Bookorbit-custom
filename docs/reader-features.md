---
title: Reader Features
nav_order: 5
---

# Reader Features

This page covers reader features that go beyond basic page turning. It is not a complete list of every reader setting. For everything that changed in each version, see the [releases page](https://github.com/uxjulia/CrossInk/releases).

## In-book Reader Options

You can change how a book looks without leaving it. Open the Reader Menu from
inside the book (press **Confirm**).

EPUB books use five icon tabs. The **Font** and **Layout** tabs hold things
such as:

- Font family and font size
- Line spacing, word spacing, and character spacing
- Margins and alignment
- Image display and [image grayscale](#images-and-grayscale)
- [Publisher Page Numbers](#publisher-page-numbers)
- [Focus Reading](#focus-reading) and [Guide Dots](#guide-dots)

Changes take effect straight away, with a live preview for font, spacing, and
margin choices. The **More**, **Dog-ears**, and **Settings** tabs hold
navigation, reading tools, and per-book settings. See the
[Reader Menu](./user-guide.md#5-reader-menu) for the full tab map and button
controls.

Layout choices such as font size and margins can be saved for just that book,
and they win over your global defaults. Status bar settings are always global.
See [Global settings and individual books](./user-guide.md#362-reader) to
restore a book to your global defaults.

If a book is slow to open or will not open because of complex publisher
styling, see [EPUB Indexing Methods](./epub-indexing.md) and
[EPUB Render Modes](./epub-render-modes.md).

## Focus Reading

Focus Reading is a reading aid that bolds the first portion of each word,
guiding your eyes to natural fixation points and helping you read faster with
less effort. Some readers, particularly those with ADHD, find it helps them
stay engaged with the text and reduces mind-wandering.

### Enabling Focus Reading

1. Open **Settings > Reader**.
2. Turn **Focus Reading** on.

You can also turn it on from the Reader Menu's **Font** tab. The book is laid
out again, just as when you change the font, so give it a moment. Your EPUB
file is not changed.

### Examples

<img src="./images/focus-reading/focus-reading.jpg" height="500" alt="Comparison of the same page with and without Focus Reading enabled" />

_Left: Focus Reading off. Right: Focus Reading on. Both using Literata._

<img src="./images/focus-reading/focus-reading-notoserif.jpg" height="500" alt="Focus Reading with Noto Serif font" />

_Focus Reading with Noto Serif font._

<img src="./images/focus-reading/focus-reading-merriweather.jpg" height="500" alt="Focus Reading with Merriweather font" />

_Focus Reading with Merriweather font._

<img src="./images/focus-reading/focus-reading-atkinson.jpg" height="500" alt="Focus Reading with Atkinson Hyperlegible Next font" />

_Focus Reading with Atkinson Hyperlegible Next font._

### Notes

Focus Reading only applies to regular body text. Already-bold text, including
headings and emphasis, is left unchanged.

## Font Sizes And Downloadable Font Ranges

CrossInk offers a wide range of font sizes, from small for dense pages to very large text.

The reader can also use font packs stored on the SD card, with a choice of size ranges. This keeps the device's built-in storage free while still giving you extra sizes and custom fonts.

Related docs:

- [SD Card Fonts](./sd-card-fonts.md)

## Custom Scalable Fonts

You can use your own TrueType
(`.ttf`) or OpenType (`.otf`) fonts. Copy the files into the `/fonts` folder on
the SD card, either together or in a folder named after the font family. Restart
the reader or refresh its font list, then choose the family from the font
picker.

For the full range of text styles, include all four faces: regular, bold,
italic, and bold italic. A family with fewer faces still works, but some styles
fall back to another face. Variable fonts and font collections are not
supported.

See [Scalable Fonts](./scalable-fonts.md) for installation details and limits.

## Reader Status Bars

The status bars are the strips at the top and bottom of the page. You can set
them up separately from **Settings > Reader > Status Bars**, or from the EPUB
Reader Menu's **Settings** tab, then **Status Bars**.

- Each bar has three left slots, one center slot, and three right slots. Fill
  each with an item such as the book or chapter title, chapter page count,
  book progress percentage, Time Left, clock, date, battery, or
  [Stable Page Numbers](#stable-page-numbers), or leave it **Empty**.
- Each bar can show a progress bar for the book or chapter, and you can hide a
  bar without losing the items you chose for it.
- **Status Bar Text Size** can be **Small**, **Medium**, or **Large** for the
  reader bars, with a separate size for the global header strip shown on other
  screens.
- **Battery** can be **Icon + %**, **Icon Only**, or **% Only**, set separately
  for the top bar, the bottom bar, and the global strip.
- XTC books use their own **XTC Status Bar** option.

The editor previews each bar where it appears while reading. These settings
apply to every book.

## Dark Reader Mode

Dark Mode reverses the display colors so text is shown light on dark in the
reader and menus. Turn it on from **Settings > Display > Dark Mode**.

You can also give **Dark Mode** to a button or gesture shortcut, to switch it
without opening Settings. See [Controls](./controls.md).

## Line, Word, And Character Spacing

Three sliders change how tight or airy the text feels, without changing the font
size. Use them when a book looks cramped, or when larger text needs more room.

- **Line Spacing** sets the space between lines, from compact to wide.
- **Word Spacing** (EPUB only) ranges from -4 to +4. Positive values add space
  between words and negative values pull them closer.
- **Character Spacing** ranges from -5 to +5 and adjusts the space between
  letters. It works in EPUB and TXT books.

To change them while reading, open the Reader Menu, then use **Font > Line/Word
Spacing** (for line and word spacing) or **Font > Reader Font > Character
Spacing**. Each slider shows a live preview. To set defaults for all books, use **Settings > Reader >
Font Options**.

Changing a spacing setting lays the book out again, so the number and positions
of pages may change.

## Publisher Page Numbers

Publisher Page Numbers show page labels supplied by the EPUB, such as the
printed page numbers from a physical edition. When the book includes labeled
page-break markers, CrossInk displays those labels in the reader margin beside
the matching content.

To turn them on, open the Reader Menu and select **Layout > Publisher Page
Numbers**, or use **Settings > Reader > Publisher Page Numbers**. If the EPUB
has no labeled page-break markers, there is nothing to show.

Publisher page markers are kept by the **CrossInk Default** and **Balanced**
render modes. **Light** and **Safe Mode** leave them out.

## Stable Page Numbers

Stable Page Numbers show a page number in the status bar, such as `120/540`,
that does not change when you change the font, spacing, or orientation. This
makes them handy for saying "I am on page 120" and finding the same place later.
They come from fixed reference-page information stored in the EPUB, not from
the current screen layout.

To turn them on:

1. Open the Reader Menu and select the **Settings** tab.
2. Select **Status Bars**.
3. Select **Top Status Bar** or **Bottom Status Bar**.
4. Choose a left, center, or right slot, then select **Stable Page Numbers**.

You can then jump to a page with **Go to Stable Page** on the Reader Menu's
**More** tab.

A page number appears only if the EPUB contains this reference information. To
add it, optimize the EPUB in the CrossInk web interface (see
[File Transfer](./webserver.md)) or with [Inky](https://inky.crossink.dev)
before copying it to the reader. In the optimizer's settings,
**Characters per Page** sets the size of a reference page. The default is 1,500
characters. Lower values make more, shorter pages, and higher values make fewer,
longer ones.

Stable Page Numbers are not publisher or printed-edition page numbers. Use
[Publisher Page Numbers](#publisher-page-numbers) when you want the page labels
provided by the book itself.

## Images And Grayscale

Choose **Images** in **Settings > Reader**, or on the Reader Menu's **Layout**
tab for one EPUB book:

- **Display** shows pictures in shades of gray (the default).
- **Display (B&W)** shows pictures in plain black and white, equivalent to the
  former **Image Grayscale** setting being off.
- **Placeholder** replaces pictures with their alternative text.
- **Suppress** removes pictures.

Gray usually looks better for photos. These options are separate from
**Text Anti-Aliasing**, which only smooths text. Existing global and per-book
image preferences are preserved.

## Select Chapter

To jump to a chapter, open the Reader Menu's **More** tab and select **Select
Chapter**. It works in EPUB and XTC books that have a chapter list. You can also
give **Select Chapter** to a button, or a Quick Actions slot to
open the list directly. See [Controls](./controls.md).

## Search Book

To find a word or phrase in an EPUB, open the Reader Menu's **More** tab and select
**Search Book** (below Auto Page Turn), then type it on the keyboard. The reader goes through every chapter
(Back stops it and keeps what it found so far) and lists the matches with the text around
each and its chapter, up to 100; a longer phrase narrows a long list. Pick a match and the
book opens on its page with the words boxed.

- Upper and lower case do not matter, and curly and straight quotes and apostrophes count
  as the same.
- Spaces and hyphens are ignored, so a word split over two lines is still found.
- Accents still count: "cafe" does not find "café".

While the search has matches, **Next Match** and **Previous Match** appear under Search
Book and step through them in order, and Search Book reopens the same list on the match you
were last at, with **New Search** at the top. The search is forgotten when you close the
book. The first search in a book reads every chapter from the EPUB; chapters you have
already opened are read from the reader's cache, which is quicker.

## Guide Dots

Guide Dots adds small dots between words. The idea comes from speed-reading guidance where focusing on the space between words can help peripheral vision pick up more of the surrounding text.

Turn it on from **Settings > Reader > Guide Dots**, or from the Reader Menu's
**Font** tab.

## Force Paragraph Indents

Some books do not show paragraph indents correctly, which can make the page look like one large wall of text.

Force Paragraph Indents adds an indent at each new paragraph regardless of how the book is formatted.

This works when **Paragraph Alignment** is set to:

- **Left**
- **Justify**
- **Book's Style**

Turn it on from **Settings > Reader > Page Layout > Force Paragraph Indents**,
or from the Reader Menu's **Layout** tab.

## Auto Page Turn

Auto Page Turn advances pages on a timer while you read, which is handy for
hands-free reading.

You can pick any interval from 5 to 120 seconds, and the reader can remember a
different interval for each book. Open the Reader Menu's **More** tab and select
**Auto Page Turn** to set it up.

## "Previously…" Recap

Open a book you put down a few days ago and a **Previously…** card shows first: the
chapter, how long the book was away ("Away for 5 days") and the last lines you read
before the page you resume on. Any button closes it and goes on reading. The
card shows once for each time you put the book down; reopening it again, or waking the
reader before you turn a page, goes straight to the page.

Set how many days count as "away" in **Settings > Reader > Recap After Time Away**: 3
days by default, from 1 to 30, or Off. The time away is measured from the last time this
reader (or a sync it took) moved the book's position, so only books read on this
firmware get a card. When the reader does not know the time, the card still shows once
but leaves out the "Away for" line.

## Peek Page

Pin one page of a book you keep going back to, such as a map, a family tree or a list of
characters, and look at it without losing your place. Open the Reader Menu's
**Location** tab and choose **Pin as Peek Page** on that page; **Unpin Peek Page** removes
it. Each book has its own pin.

From anywhere in the book, **Go to Peek Page** in the same tab jumps to it, and **Back
from Peek Page**, Back or the shortcut again returns exactly where you were. Set **Peek
Page** as a power-button action in **Settings > Controls** to do both with one press. If
you close the book or the reader sleeps while the peek page is open, it reopens where you
were reading, not on the peek page.

## Sleep at Chapter End

Read to the end of a chapter, or a few, and let the reader go to sleep there. In the
Reader Menu's **More** tab, **Sleep at Chapter End** steps through Off, 1 chapter, 2
chapters and 3 chapters. When you turn into the chapter after the last one counted, the
reader saves that page and sleeps, so waking it opens the new chapter. The countdown lasts
until you close the book; turning back or jumping elsewhere does not count chapters.

## Time Left

CrossInk can show an estimate of the time left in the current chapter or book.
Add **Time Left** to a [status bar](#reader-status-bars) to see it.

The estimate is based on how fast you have been reading recently. Jumps such as
skipping a chapter, going to a bookmark, or following a footnote do not throw it
off.

If the estimate was thrown off by unusual reading (for example, skimming), use
**Reset Reading Pace** in the EPUB Reader Menu's **Settings** tab to start
learning again from fresh page turns.

## Dog-ears

In this fork bookmarks are called dog-ears, everywhere on the reader.

You can:

- Add a dog-ear while reading
- See a folded corner on dog-eared pages
- Open a dog-ear list
- Jump back to saved locations
- Delete individual dog-ears

### Folding a page

Hold **Confirm** on a page to fold its corner, and
hold it again to unfold it: a dog-eared page shows a small folded corner at its top
right, whatever the status bars show. On a folded page the top status bar's right-hand
items (the battery, usually) move left of the corner so the two never overlap. **Next Dog-Ear** and **Previous Dog-Ear**, in the
Reader Menu's **Location** tab beside **View Dog-Ears**, jump to the nearest dog-eared
page after or before the one you are on; with none that way, a short note says so.

Holding **Confirm** toggles the dog-ear by default. To give the hold another action, change
**Settings > Controls > Front Buttons > Long-press Menu**. A reader updated from an older
build that had it set to **Off** gets the new default once; choosing **Off** again keeps it
off.

## Clippings And Highlights

CrossInk supports EPUB text clippings from the reader. Use **Create Clipping**
from the reader menu or a configured shortcut, select text, and save it.

Move the cursor with the direction buttons, press **Select**
at the first word, move to the last word, then press **Done**.

A saved clipping is used in three ways:

- It appears as a highlight in the reader
- It appears in the in-app clipping list for that book
- It is appended to `/My Clippings.txt` on the SD card in a Kindle-style text format

The in-app clipping list is stored separately from the text export. Deleting a
clipping from CrossInk removes the saved clipping and highlight from the device
UI, but it does not rewrite old entries that were already appended to
`/My Clippings.txt`.

Open **Clippings** from the Reader Menu's **Dog-ears** tab after saving a
clipping. **Confirm** opens the selected one, and holding **Confirm** offers to
delete it. Deleting removes the in-app
clipping and its highlight, not an entry already exported to
`/My Clippings.txt`.

## Reading Stats

CrossInk keeps track of your reading time for each EPUB and XTC book and adds
it up into all-time totals. To see a book's **Reading Stats** without opening
it, long-press the book in **Library** or **Browse Files** and choose **Reading
Stats**.

Tracked stats include:

- Total reading time
- Number of sessions
- Pages turned
- Average session time
- All-time totals, including total books read
- Reading time for each day, with today's total and a 7-day average on the
  **This Device** stats page
- The last 12 months on the **Last 12 Months** page (between the book's page and
  **This Device**): days read, reading time, best month, current and best streak,
  books finished this year, a one-square-a-day calendar and the days of the week.
  These are the numbers Home's **Year in reading** tile shows, and selecting that
  tile opens this page. Once the reader has synced with BookOrbit they come from
  BookOrbit, so they include reading on its website and other devices. The
  **This Device** page counts this reader alone, since tracking began.

Newer versions add reading-streak and time charts, editable stat dates, idle-time
filtering, reset controls, and backups. Reading stats can also be shown as a
sleep screen, including **Minimal Stats**.

For sharing totals between two readers, see [Reading Stats Sync](./reading-stats-sync.md).

### Turn tracking on or off

The switch for all books is **Settings > System > Reading Stats > Track Reading
Stats**. When it is off, CrossInk stops recording new stats. It does not delete
anything you have saved. Turn it back on and your history returns and recording
resumes. Reading done while tracking was off is not added afterwards.

While tracking is off, the menus and Home screens that show stats hide them. The
Dashboard can still show a saved Time Left estimate. The **Reading Stats** and
**Minimal Stats** sleep screens fall back to the regular **Minimal** sleep
screen. The switch itself always stays in Settings so you can turn tracking back
on.

You can also pause stats for a single book while tracking is on. For an EPUB,
use **Track Reading Stats** in the Reader Menu's **Settings** tab. For an XTC
book, use it in its Reader Menu. You can also find it in the book's **Library**
or **Browse Files** menu. Pausing keeps the book's saved stats, stops adding new
ones (including to the all-time totals), and hides that book's **Reading
Stats** view. Turn it back on to show the history and resume recording.

## Nearby Position Sync

CrossInk can copy your place in an EPUB from one nearby CrossInk reader to
another, directly and without Wi-Fi or an account. Open the same EPUB on both
readers, then open **Nearby Position Sync** on both. It is in
the Reader Menu's **Dog-ears** tab. You can also give it to a shortcut. Press
**Share** on the reader that is already at the correct page.

The receiving reader shows the incoming position and only applies it after you
confirm it.

For details and troubleshooting, see [Nearby Position Sync](./nearby-position-sync.md).

## Finished Books And Read Folder

You can mark a book as finished from the Reader Menu's **Settings** tab (the
same row changes to **Mark as Unfinished** afterwards). At 99% progress,
CrossInk also asks whether to mark the book as finished.

Finished EPUB and XTC books show a checkmarked book icon in **Browse Files** and
in the **Library** list, so you can see at a glance what you have read.

Marking a book as finished also counts toward your total **Books Read** stat.
You can mark books as finished from **Browse Files** without opening them.

With BookOrbit set up, the mark also turns the book to Read there (or back to Reading when you
mark it unfinished), however far you got in it. It goes up straight away when Wi-Fi is on,
otherwise with the next sleep sync or BookOrbit Sync. A status you change in BookOrbit later
stays as you set it.

### Reading Status

With BookOrbit set up, the reader asks **How are you reading this book?** the first time you open an
EPUB that was never opened on it:

- **Reading**: BookOrbit shows the book as Reading, and it syncs as usual.
- **Rereading**: BookOrbit shows the book as Rereading, and it syncs as usual. BookOrbit only makes a
  reread of a book it has as read, so one it never had as read is marked read first, which counts as
  a finish on that day.
- **Just previewing**: nothing about the book goes to BookOrbit (status, page, reading time,
  highlights, dog-ears, rating, finished mark), and your time in it is left out of the reader's own
  stats. BookOrbit Sync does not run for it.

A book already known as read starts on Rereading, and opens at its beginning. **Back** closes the
book without an answer, and the question comes back at the next open. The answer goes to BookOrbit
with the next sync, so it works without Wi-Fi.

Change it at any time with **Reading Status**, on the Reader Menu's **Settings** tab. Going from Just
previewing to Reading or Rereading starts syncing from there: your page, highlights and rating go up,
the time you spent previewing does not.

### Rate This Book

With BookOrbit set up, the end-of-book screen of an EPUB shows **Rate this book** and five
stars above the list of what to read next. Ratings go in half stars, like BookOrbit's: 3.5
shows three full stars and half of the fourth. The list's first row stays selected, so
Confirm still opens it. Press **Up** (or **Left**) from that row to reach the stars, then
**Left** and **Right** to take away or add half a star (hold the button to move a whole
star), and **Confirm** to save. The label then reads **Rating saved**.

**Rate Book** in the Library's and Browse Files' book menu (hold Select on a book) offers No
rating, then 0.5 to 5 stars in half steps. In both lists every EPUB shows five stars at
the right of its row, empty until it is rated and filled to its rating after that; in the
Library's grid they sit on a small pill at the foot of the cover.

The rating is saved on the SD card at once, in `.crosspoint/book_ratings.txt`, and goes to
BookOrbit straight away when Wi-Fi is already on, otherwise with the next sleep sync. No
stars clears the rating there too. The sleep sync also reads BookOrbit's ratings of the books
on the card, so a book you rated in BookOrbit shows its stars here. BookOrbit gives readers
whole stars only (3.5 comes down as 4), but a half star you gave on the reader stays as it
is. A rating saved on the reader and not yet sent wins over BookOrbit's until it goes out. BookOrbit keeps a book's
rating unchanged when its rating field is locked in the book's metadata, without saying so.

Two optional settings in **Settings > System > Files & Cache** tidy up after
finished books: **Move Finished Books to Read Folder** moves them to `/Read/` on
the SD card, and **Clear Finished Books from History** removes a book from your
recent books once you reach its end.

## Reader Controls And Shortcuts

CrossInk adds reader-focused control options beyond the default button mappings.

Examples include:

- Reader-only front-button actions
- Front and side button mappings that follow the current orientation
- Tilt page turns
- Shortcut actions on the Power button and button combinations
- Side-button shortcuts for changing font size, chapter, or orientation
- Quick access to Controls from the Reader Menu's **Settings** tab

For the full controls reference, see [Controls](./controls.md).

## BookOrbit Home

**BookOrbit Home**, the only Home theme, shows the Home screen as pages of tiles. Clock, date and battery stay in the status bar, which you configure as usual.

It comes with four pages, each about one thing:

- **Home**: the book you are reading, with its chapter, progress and time left, its Book stats beside the other books you are reading, its series, when you will finish it, its dog-ears and today's reading.
- **BookOrbit** (with a BookOrbit account, after the first sync): when the reader last synced and its update, the **Just downloaded** and Discover shelves, and what Download Missing Books did in its last sleep sync. Selecting a book opens it if it is on the card; otherwise it downloads, behind Home under a short "Downloading..." notice when Wi-Fi at Home is connected, and gets its checkmark when it lands.
- **My year**: a year of reading, one square a day, the times of day and days of the week you read, your streak, the books finished this year, the books read most and this month's reading. The page is hidden while **Track Reading Stats** is off.
- **My books**: the highlight of the day in a big box, a book picked for you, the words you looked up, what is on the card, your ratings and the books gathering dust.

**Add a page** still offers the Library and Statistics pages of the first releases. **Just downloaded** (X4 Classic) takes the place of Recently Added in Customize's shelf list: the last 8 books **Download Missing Books** brought to the card, the ones most recently added to BookOrbit first.

**Left** and **Right** turn pages, **Up** and **Down** move between the tiles of the page, **Confirm** opens the selected tile (the current book first, so one press resumes reading), and **Back** opens the menu with everything else, Settings included. **Back** from a screen opened from that menu (Library, Browse Files, BookOrbit, Plugins, File Transfer or Settings) comes back to the menu with that entry still selected, and **Back** again closes it; leaving a book still goes straight to Home. On touch devices, tap a tile, swipe left or right to change page, swipe up for the menu and down for Settings.

**Customize** in the menu changes the page on screen: rearrange it with one of fifteen layouts or one you drew, and pick the widget of each slot, any widget fitting any slot; add, rename, move and delete pages, up to five; draw, rename and delete up to five layouts of your own; or restore the default pages. A shelf can list Discover, Recently added, Want to Read, or one of your collections or SmartScopes, six different shelves at most across the pages. The web portal's **Home Screen** tab does the same from a computer or phone, with a preview the reader draws itself. The [BookOrbit Home guide](./bookorbit-home.md) walks through every step, the layouts and the widgets.

Covers drawn at a new size are prepared when you save, without the network; a cover the device has not fetched yet comes with the next sync.

Opening Home never uses the network. With a BookOrbit account, the goal, the badge, the highlight of the day, the shelves and reading from your other devices are refreshed by **Sync on Sleep**, or by selecting the BookOrbit tile. That tile shows how old the data is, and a message tells you what the refresh is doing while it runs. Reading on the device counts on Home straight away, books you finish included in the goal; once a sync has sent that reading to BookOrbit, the next refresh shows the server's own numbers. Without an account, every tile that needs one gives way to your own numbers.

Reading time per day needs a date, so it starts counting once the device has set its clock over Wi-Fi for the first time.

