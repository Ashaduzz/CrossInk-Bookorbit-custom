---
title: Reading Stats Sync
nav_order: 7
---

# Reading Stats Sync

Reading stats reach BookOrbit with every BookOrbit sync; see
[Reading statistics](../README.md#reading-statistics). This page is about the other
way: two nearby readers sharing their all-time totals directly.

## Nearby Stats Sync

Nearby Stats Sync shares all-time totals directly between nearby CrossInk
readers. It does not need a Wi-Fi network, server, or account.

### What Gets Synced

- Reading sessions
- Reading time
- Pages turned
- Completed books

It does not copy books, per-book positions, bookmarks, clippings, or settings.
For your place in a book, use [Nearby Position Sync](./nearby-position-sync.md).

Each reader keeps its own totals and a saved copy of the other reader's totals.
The combined view uses those copies until you sync again. Other readers' totals
are not uploaded as reading done on this reader.

### How Nearby Sync Works

1. Turn reading stats tracking on for both readers.
2. On both, open **File Transfer > Nearby Device > Nearby Stats Sync**.
3. Keep the readers close together and press **Sync** on one reader only.
4. Wait for completion. Reading Stats now includes both readers' totals.

Repeat the sync after more reading to update the combined totals. Avoid manually
copying stats files between readers, since this can count the same history twice.

To stop showing nearby totals on one reader, back up the SD card, then remove
only `/.crosspoint/synced_stats/` using a computer. This keeps that reader's own
stats. Opening Nearby Stats Sync creates the folder again.

To reset this reader's own totals, use **Settings > System > Reading Stats >
All-time Stats > Reset All-time Stats**.
