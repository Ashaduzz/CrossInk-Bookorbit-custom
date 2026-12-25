# BookOrbit Home

**BookOrbit Home** is the Home screen: pages of tiles, modeled on BookOrbit's
own dashboard. Out of the box it has four pages, each about one thing: **Home** (the
book you are reading), **BookOrbit**, **My year** and **My books**. Every page can be
rearranged. You can add pages, draw your own layouts,
and pick what each tile shows, either on the reader or from the web portal.

![The four default pages on an Xteink X4 Classic: Home, BookOrbit, My year and My books](images/bookorbit-home/overview.png)

_Screenshots taken in the simulator, with invented books, covers and reading data._

- [Without an account](#without-an-account)
- [Getting around](#getting-around)
- [The default pages](#the-default-pages)
- [Customizing on the reader](#customizing-on-the-reader)
- [Customizing from the web portal](#customizing-from-the-web-portal)
- [Layouts](#layouts)
- [Widgets](#widgets)
- [Limits](#limits)
- [Where the data comes from](#where-the-data-comes-from)
- [Troubleshooting](#troubleshooting)

## Without an account

BookOrbit Home is the only Home theme, so there is nothing to turn on. It works
without a BookOrbit account. The tiles that need the server then use the reading done on
the device. With an account (see
[Setting up your BookOrbit account](../README.md#setting-up-your-bookorbit-account)),
you also get the catalog's shelves, the yearly goal, the next badge, the highlight of the
day and the reading from your other devices.

## Getting around

| | Buttons |
| --- | --- |
| Change page | **Left** / **Right** |
| Move between tiles | **Up** / **Down** |
| Open a tile | **Confirm** |
| Menu (Settings, Customize…) | **Back** |

The dots at the top right show which page you are on. On Home, **Confirm** first opens
the current book, so a single press resumes reading.

## The default pages

- **Home** is about the book you are reading:
  - the current book, with its chapter, progress and time left;
  - its Book stats beside the other books you are reading;
  - its series: where the book stands in it, and the books you have read;
  - when you will finish it, its dog-ears, and how long you read today.
- **BookOrbit** is about what the server brings:
  - when the reader last synced (select it to sync) and the reader's own update;
  - the Just downloaded shelf (Recently added on the other readers), then Discover. The
    shelves are the two **BookOrbit Sync > Home** chose, bottom one first;
  - what Download Missing Books did in its last sleep sync.

  A book that is not on the card yet downloads when you select its cover, then Home
  comes back. The page needs a BookOrbit account and appears after the first sync.
- **My year** is about your reading over the year:
  - a year of reading, one square a day;
  - what time of day you read, and your streak;
  - the books finished this year, and the books you read most;
  - this month's reading, and on which days of the week you read.

  The page is hidden while **Track Reading Stats** is off.
- **My books** is about the books on the card:
  - the highlight of the day, in a big box (the books never opened, without an account);
  - a book picked for you, and the words you looked up;
  - how many books are on the card and how full it is, with your ratings under it;
  - the books gathering dust.

Without reading statistics, Home shows the current book, the BookOrbit tile, the other
books you are reading and what is on the card instead.

The **Library** and **Statistics** pages of the first releases are still there: add
them with **Add a page**.

## Customizing on the reader

Open the menu (**Back**) and choose **Customize**. Its choices act on the
page on screen, so turn to the page you want to change first. Choices that do not apply
there are left out. For example, Home cannot be renamed, moved or deleted.

![Customize opened over a page, listing Edit this page, Rename this page, Reset this page, Move this page left and right, Add a page, Delete this page, Layouts and Restore the default pages](images/bookorbit-home/customize-menu.png)

### Editing a page

1. Choose **Customize > Edit this page**. The page stays in view, with a frame around
   each slot. The layout's name and number show at the top.
2. **Left** and **Right** go through the layouts: the fifteen built-in ones, then yours.
3. **Up** and **Down** select a slot. **Confirm** opens the widget list. Pick a
   widget, or **Empty** to leave the slot blank.
4. **Back** saves the page.

![Editing a page: the selected slot framed, the layout's name at the top, and the widget list](images/bookorbit-home/edit-page.png)

Any widget fits any slot: a bigger slot shows more of it. Changing layout keeps the
widgets in their order. If you come back to the first layout before saving, the page is
as it was. **Customize > Reset this page** brings back the page's original tiles.

### Choosing a shelf

The widget list has five kinds of shelf:

- **Discover**, **Recently added** (on the X4 Classic, **Just downloaded** in its place: the books Download Missing Books brought to the card) and **Want to Read** list those shelves of your
  BookOrbit library.
- **Collection** and **SmartScope** open the list of your collections or SmartScopes, as
  **BookOrbit Sync > Home > Refresh lists** last fetched them. With an account, **Refresh
  lists** at the end of that list fetches them again.

The pages can list six different shelves at most, hidden pages included: that is what one
sync fetches. When you save a page with a shelf the reader has not fetched yet, Home
syncs straight away.

### Adding, renaming, moving and deleting pages

- **Add a page** puts a new page after the one on screen, up to five pages in all. It
  can start empty (it then opens in the editor), or like one of the default pages
  (BookOrbit, My year, My books) or the Library or Statistics page of the first releases. The keyboard names it first; **Back** on the keyboard adds nothing.
- **Rename this page** opens the keyboard on the page's name. Clear the name to go back
  to the default one, which follows the reader's language.
- **Move this page left** / **Move this page right** put the page before or after the
  next page you can see. Customize then opens again on the same choice, so pressing
  **Confirm** again moves the page one more step. Home always stays first.
- **Delete this page** removes the page once you confirm (Cancel is selected first). A
  deleted BookOrbit, My year or My books page can come back with **Add a page**.

Two pages cannot have the same name, whatever the case of the letters. A name another
page already has gets a number: a second "Library" becomes "Library 2". An unnamed empty
page is called "Page" and its number.

### Drawing your own layouts

**Customize > Layouts** lists the layouts you drew, up to five, then **New layout**,
which starts from the layout of the page on screen.

1. The page becomes the grid of 24 cells, 4 across and 6 down, with your layout's tiles
   drawn on it.
2. Move over the cells with the four buttons.
3. **Confirm** opens the tile sizes: 1×1, 2×1, 4×1, 2×2 and 4×2, plus **Remove the tile**
   when the cell has one.
4. The new tile starts on the selected cell and replaces the tiles it overlaps. It moves
   back inside the grid if it would pass the right or bottom edge.
5. **Back** saves the layout.

![Drawing a layout: a row of a 1×1, a 2×1 and a 1×1 above larger tiles, with the tile sizes list open](images/bookorbit-home/draw-layout.png)

A tile can start on any column it fits from, so a row can hold a 1×1, a 2×1 and another
1×1. Cells can stay empty, and a layout holds up to 16 tiles. Your layouts come after the
fifteen built-in ones in **Edit this page**. If you change a layout that pages use, those
pages lose the widgets of the slots it no longer has.

Selecting one of your layouts in **Layouts** offers:

- **Edit its tiles** opens it in the grid again.
- **Rename this layout** opens the keyboard. A layout is called "Custom" and its number
  until you name it. A name that a built-in layout or another of yours already has gets
  a number, for example "Mosaic 2".
- **Delete this layout** frees its place. It refuses while a page uses the layout.

### Restoring the default pages

**Customize > Restore the default pages** brings back Home, BookOrbit, My year and My books as
they first were, and deletes your layouts. It asks first, with Cancel selected, and only
shows once something has changed.

## Customizing from the web portal

The web portal edits the same pages from a computer or phone, with a bigger view and a
preview drawn by the reader itself.

1. On the reader, go to Home and wait for the Wi-Fi icon next to the battery (with
   **Wi-Fi at Home** on), or open **File Transfer** and choose **Create Hotspot** when no
   Wi-Fi network is at hand.
2. Open `http://library.local/`, or the address the reader shows, in a browser on the
   same network.
3. Open the **Home Screen** tab.

![The Home Screen tab: page tabs, the drawn layouts to choose from, a list per slot, and the reader's preview of the page](images/bookorbit-home/portal.png)

- **Pages**: the tabs at the top select a page. **Add page** adds one after it, from the
  template and name next to the button.
  - Next to the selected page's **Name** field, **←** and **→** move it, and **Delete
    page** removes it.
  - **Reset to …** brings back its original tiles.
- **Layout**: every layout is drawn, so you can see its tiles before choosing it.
- **Widgets**: one list per slot. Shelves show your collections and SmartScopes by name.
  **Refresh lists** fetches them from the BookOrbit server again. It needs the reader to
  have joined a Wi-Fi network; a hotspot cannot reach the server.
- **Preview**: a moment after each change, the reader draws the page with its own data
  and sends it to the browser.
- **Your layouts**: **New layout** starts from an empty grid.
  - Select a cell, then the size of the tile that starts there. **Remove the tile**,
    **Clear** and **Delete layout** take tiles away.
  - Name the layout in the **Name** field.

![Drawing a layout in the portal: the grid with its tiles, the size buttons and the layout's name](images/bookorbit-home/portal-layouts.png)

Nothing changes on the reader until you press **Save**, which writes every page and layout
at once. Home shows them the next time it opens.

**Restore defaults**, next to Save, puts the editor back to the default four pages
without your layouts. Save to keep that.

A name another page or layout already has turns its field red, and the message says
which page or layout has it. Save refuses until you rename one of them. The preview still
draws the page, so you can try names out.

## Layouts

Fifteen layouts come with the theme. The first eleven are below: the first three are
those of the first releases' pages, and **Statistics, wide** is the Statistics layout
without the badge slot. The last four, **Now reading**, **BookOrbit**, **My year** and
**My books**, are those of the default pages, as the picture at the top shows them.

![The first eleven built-in layouts: Home, Library, Statistics, Reading, Statistics wide, Mosaic, Dashboard, Magazine, Columns, Bands and Compact](images/bookorbit-home/layouts.png)

## Widgets

Every widget comes in five sizes: 1×1, 2×1, 4×1, 2×2 and 4×2. A small tile keeps the
essentials, and a large one adds details: a cover, a chart, more books.

Text always fits its tile. A figure too wide for its tile is drawn smaller, then drops its
least telling part: "245h 58m" becomes "245h", and 284,310 becomes "284k". A long title takes
a second line where there is room, and otherwise ends in "…". Titles are set in the book
typeface, or in the reader's usual font when that typeface has no letters for their script.

| Widget | Shows |
| --- | --- |
| Current book | The book being read: its cover and progress, then its title, author and time left as the tile grows. |
| Also reading | The other books being read, on the card first, then those the server knows you are reading elsewhere. |
| Finish by | When the current book should be finished, at your pace of the last two weeks. |
| Highlight of the day | The server's highlight of the day and its book. |
| Streak | The days read in a row: the last seven as dots, the last weeks as a calendar. |
| This week | The minutes read on each of the last seven days. |
| This month | The time read so far this month, how far that is toward last month's whole time ("62% of Nov"), the days read this month and last month's time. Selecting it opens Reading Stats. |
| Yearly goal | Your BookOrbit yearly goal and the pace toward it, or the books finished on the device without one. |
| Year in reading | The year as one square a day, darker for more reading. |
| Moments | When in the day you read: morning, afternoon, evening and night. |
| Days | On which days of the week you read. |
| Records | Your all-time reading time, pages, books finished and best streak. |
| Activity | How you read: sessions, their length, your pace and the days read. |
| Reading speed | Pages an hour over all your reading and in the current book, how the book compares with your usual pace, and its seconds per page. Selecting it opens Reading Stats. |
| Finished this year | How many books you finished this year (BookOrbit's count when it knows more), with the latest of them and the day each was finished. Selecting a book opens it. |
| Most read | The books in your recent list with the most reading time, up to five, with their time. Selecting a book opens it. |
| Rate these | Finished books in your recent list that have no rating yet, up to five, and how many there are. Selecting one opens the star picker; once rated, it leaves the list. |
| Your favourites | Your highest-rated books on the card, up to five, with their stars. Selecting one opens it. |
| Ratings summary | How many books on the card are rated, their average, and a chart of how many got each number of stars (a half star counts with the star above it). |
| Next badge | The server's next badge and how far along you are. |
| Discover, Recently added, Want to Read, Collection, SmartScope | A shelf of your BookOrbit library, with its covers. |
| Catalog | The server's catalog, with links to its authors and series in the larger sizes. |
| Authors / Series | The catalog's authors or series, to browse. |
| On card | The books on the card, how many came from the catalog, and how full the card is. |
| BookOrbit | When the reader last synced; selecting it syncs. Without an account, it opens the Library. |
| Series progress | The series you are reading (the first of your recent books in one): where the book you are reading stands in it, such as "Book 2 of 3" (2/3 in the small size), beside a bar of the books you have read, then its books with the one you are reading in bold. Only the books on the card count, in the order of their own series numbers; when the book you are reading is not among them, the tile says how many are read ("3 of 7 read"). Selecting a book opens it. |
| Pick for me | A book on the card you have never opened, a different one each day, with its cover when the reader has made one. Selecting it opens it. |
| To-read pile | How many books on the card you have never opened, and the covers of the newest of them. Selecting a cover opens the book; in the small sizes, selecting it opens the Library. |
| Gathering dust | The books you started and have not read for 30 days or more, the longest first, with the days since. Selecting a book opens it. |
| Downloads | What **Download Missing Books** did in its last sleep sync: the books it got, the ones still missing ("12+" when it stopped before looking at them all), the books in BookOrbit, and why and when it stopped. |
| Peek page | Whether the current book has a pinned Peek Page, with its title. Selecting it opens the book on that page. |
| Dog-ears | How many pages of the current book are dog-eared, and the newest one's chapter and first words. Selecting it opens the book's dog-ear list. |
| Words looked up | The newest words looked up in the dictionary, from any book, and in the larger sizes the start of the newest word's definition. Selecting it opens **My Words** (see the [Dictionary guide](dictionary.md#my-words)). |
| Book stats | The current book's own figures: time read, time left, sessions, pages, seconds per page, start date, progress, finished. Selecting it opens Reading Stats. |
| Next in series | The book on the card that comes after the current one in its series, with its number. Selecting it opens it. When it is not on the card, selecting the tile finds the book numbered after the current one in BookOrbit, downloads it and opens it, as the end-of-book screen does. |
| Today | The date, the minutes read today, and this week's time and your streak in the larger sizes. Selecting it opens Reading Stats. |
| Shortcuts | Search, Settings, File Transfer and Sleep, each one a button of its own. |
| Battery | The battery level and about how many days it lasts at your recent use, or "Charging". Selecting it opens Battery Use. |
| Battery use | How much battery the reader uses a day asleep, an hour awake and per sleep sync, from **Battery Use**. Selecting it opens Battery Use. |
| Updates | The build installed, or the newer one the sleep sync found waiting. Selecting it opens **Check for Updates**, which asks before installing. |

Next in series and Series progress find the series in the books on the card: each book's
own series name and number, from its metadata, as the Library's index keeps them. Names
match whatever their capitals and accents. BookOrbit is only asked when you select Next in
series and the next book is not on the card.

Pick for me, To-read pile, Gathering dust and Series progress read the Library's index and
each opened book's progress file: a book with no progress was never opened, and the day its
progress last changed is the day it was last read. They count EPUBs only, and need the
Library to have been opened (or a sleep sync to have run) once. The pass runs again only
when the day, the Library or the book last opened changes (`home_card_books.bin`).

The statistics widgets use the reading recorded on the device, and the server's numbers
once a sync has brought them. The server-only widgets (Highlight of the day, Next badge,
shelves, Catalog, Authors, Series) need a BookOrbit account.

Selecting the Year in reading widget opens **Reading Stats** on its **Last 12 Months**
page, which shows the same numbers the statistics widgets do, worked out the same way: from BookOrbit once a
sync has brought them (reading on every device and the website), from this reader before
that. The page after it, **This Device**, is different on purpose: its "This Reader, All
Time" card counts only this reader, since stats tracking began on it, so its reading time
can be higher or lower than the 12-month figure.

## Limits

| | At most |
| --- | --- |
| Pages | 5, Home included |
| Layouts of your own | 5 |
| Tiles in a layout | 16 |
| Different shelves on all pages together | 6 |
| Page or layout name | 23 bytes (fewer characters with accents or non-Latin scripts) |

The web portal's **Home Screen** tab has English labels, but the reader supplies the
names of pages, widgets and shelves in its own language. On the reader, the Customize
menus follow the reader's language, except in Belarusian, Bulgarian, Kazakh, Persian,
Russian and Ukrainian. Their language packs are nearly at the reader's 64 KB limit, so
only the **Customize** entry is translated, and the menus behind it are in English.

## Where the data comes from

Opening Home never uses the network. It draws from what is on the SD card:

- the books you read;
- the statistics recorded on the device;
- a snapshot of your BookOrbit data.

**Sync on Sleep**, or selecting the BookOrbit tile, refreshes the snapshot: the goal, the
badge, the highlight, the shelves and their covers, and reading from your other devices.
Reading on the device counts straight away. Once a sync has sent it to BookOrbit, the next
refresh shows the server's own numbers.

Covers drawn at a new size are prepared when you save a page, without the network. A
cover the reader has not fetched yet comes with the next sync.

The pages and layouts are saved in `/.crosspoint/bookorbit_home_pages.bin` on the SD card.
Deleting that file has the same effect as **Restore the default pages**. See
[File Formats](./file-formats.md) for its layout.

## Troubleshooting

- **The BookOrbit or Library page is missing.** It needs a BookOrbit account and a first
  sync: put the reader to sleep with **Sync on Sleep** on, or select a BookOrbit tile on
  another page.
- **The My year or Statistics page is missing.** Turn on **Track Reading Stats**.
- **A shelf shows no covers.** The shelf has not been fetched yet. Select the BookOrbit
  tile, or wait for the next Sync on Sleep.
- **A collection or SmartScope is not in the list.** Use **Refresh lists**, at the end of
  that list on the reader, or in the portal while the reader has joined a Wi-Fi network.
- **"At most 6 different shelves".** Your pages already list six different shelves.
  Replace one, or delete a page that lists one.
- **"A page uses this layout".** Give that page another layout first, then delete the
  layout.
- **The portal's preview says there is not enough memory.** Try again in a moment. The
  reader draws the preview while its Wi-Fi is on, with little memory to spare. Saving does not need the preview.
