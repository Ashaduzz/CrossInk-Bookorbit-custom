---
title: Controls
nav_order: 6
---

# Controls

The **Controls** menu lets you decide what each button does. You do not need to change
anything to start reading. The defaults work for most people.

To open it, go to **Settings > Controls**: **Power Button**, **Front Buttons**, **Side
Buttons**, **Quick Actions**, **Tilt Page Turn**, **Tilt Direction** and **Menu
navigation**.

## Settings Menu Layout

### Power Button

- **Short-press** action
- **Long-press** action
- **Power + Up Combo** action
- **Quick-return from Footnotes** (appears only after you assign **Footnotes** to a button)

### Front Buttons

- **Remap Buttons**
- **Remap Buttons (Reader)**
- **Orientation Aware** (**No**, **Nav Buttons**, or **All Buttons**)
- **Long-press** behavior (in the reader only): **Off**, **Chapter Skip**, **Change Font Size**, or **Orientation Change**
- **Long-press Back** action (in the reader only)
- **Long-press Menu** action (in the reader only)

> [!NOTE]
> Some of these actions could work everywhere, but the front buttons mean
> different things on different screens. So these actions only apply inside the
> reader.

### Side Buttons

- **Orientation Aware**
- **Up + Down Combo**
- **Left/Up** short-press and long-press actions
- **Right/Down** short-press and long-press actions

### Menu navigation

**Directional** is the default. Choose **Legacy** to get
the older button behavior back in Settings and the Reader Menu.

## Side Button Actions

Open **Settings > Controls > Side Buttons** to give each side button a
**Short-press** action (a quick press) and a **Long-press** action (hold for
about 0.7 seconds). You can set **Left/Up** and **Right/Down** separately.
These actions apply while reading. A long press does not also run the short
action.

By default, **Left/Up** goes to the previous page (long press: previous
chapter) and **Right/Down** goes to the next page (long press: next chapter).

Alongside the shortcut actions listed [below](#power-back-and-menu-button-actions),
you can choose:

- **Previous Page** or **Next Page** to swap page-turn directions or make both
  buttons advance.
- **Previous Chapter** or **Next Chapter** for EPUB chapter navigation.
- **Increase Font Size** or **Decrease Font Size** for EPUB/TXT text.
- **Rotate Page CCW**, **Rotate Page CW**, or **Rotate Page 180°** for EPUB/TXT
  orientation changes. The labels describe the direction the page turns.
- **Ignore** to leave a press unassigned.

XTC books have pages saved as images, so font-size and page-rotation actions do not
apply. **Orientation Aware** is a separate switch that makes the buttons follow
the way you hold the device.

## Power, Back, and Menu Button Actions

These settings let you put a shortcut on a button press you would not
otherwise use.

Defaults:

- Power **Short-press**: **Ignore**
- Power **Long-press**: **Sleep/Wake**
- **Long-press Back** (in the reader): **Browse Files**
- **Long-press Menu** (in the reader): **Toggle Dog-Ear**
- **Power + Up Combo**: off

Available actions include:

- **Ignore**
- **Sleep** (also available to the combo shortcuts). On the
  Power button this appears as **Sleep/Wake**, together with **Sleep** and
  **Wake**, which do only one of the two.
- **Next Page**, **Previous Page**
- **Select Chapter**
- **Toggle Dog-Ear**
- **Peek Page**: opens the book's pinned Peek Page, and returns to where you were on the next press (EPUB reader)
- **Reading Stats** (only when reading stats tracking is on)
- **Mark as Finished**
- **Refresh Screen**
- **Change Font**, **Guide Dots**, **Focus Reading**, **Dark Mode**
- **Auto Page Turn**
- **Tilt Page Turn**
- **BookOrbit Sync**, **Nearby Position Sync**
- **Library**, **Browse Files**
- **File Transfer**, **Calibre Wireless**, **Join a Network**, **Create Hotspot**
- **Take Screenshot**
- **Footnotes**
- **Create Clipping**, **Look Up Word**
- **Quick Lock**, **Quick Actions**
- **Back/Home**, **Home/Reader**

Not every list offers every action. For example, **Long-press Back** and
**Long-press Menu** have no **Next Page**, **Previous Page**, or **Nearby
Position Sync**, and the **Power + Up Combo** has no **Tilt Page Turn**.

Power short- and long-press actions are separate. A short press wakes the
device only when its **Short-press** action is **Sleep/Wake** or **Wake**.
**Sleep** only puts an awake device to sleep; **Wake** does nothing while the
device is awake. Holding Power always wakes a sleeping device. For the full
startup instructions, see [Power On / Off](./user-guide.md#power-on--off).

Assign **Library** to the Power button, **Long-press Back** or **Long-press
Menu**, the combo shortcuts, or Quick Actions to open the book
list directly.

## Power + Up Shortcut

The **Power + Up** shortcut runs the action selected in **Settings > Controls >
Power Button > Power + Up Combo**. It is off by default. Press the **Power** and
**Up** buttons together to use it, then release both before using
another shortcut.

It can run most of the same actions as the Power button, including **Quick
Lock**. The **Power + Down** screenshot shortcut is separate and always
works.

## Up + Down Shortcut

**Settings > Controls > Side Buttons > Up + Down Combo** runs an action when you press
both side buttons together. It is off by default.

## Quick Actions Triggers

**Quick Actions** is a small menu of five actions you pick yourself. Open
it from **Settings > Controls > Quick Actions**, choose one **Shortcut** to open
the menu, and choose the five actions. **Quick Lock** and **Quick Actions**
themselves cannot go in the menu.

A shortcut can only belong to one thing. Choosing a trigger for Quick Actions
replaces whatever that button press did before. The available triggers are
short- or long-press Power, **Power + Up Combo**, **Up + Down Combo**, each
side-button short or long press, **Long-press Back** and **Long-press Menu**.

## Quick Lock

**Quick Lock** temporarily disables the buttons while
leaving the current screen visible. A lock badge appears on the display while
the device is locked. It is useful when carrying the reader or setting it down
while reading.

You can assign Quick Lock to any shortcut, such as **Power + Up**, a Power
button press, a side button, or a long press of **Back** or **Menu**. Use the
shortcut to lock. While locked, only that same shortcut unlocks; all other
buttons (including **Power + Down** screenshots) stay locked.

Quick Lock still follows the regular **Time to Sleep** setting. If the timeout
expires, the device sleeps and restores the lock when it wakes. Reading timers
pause while Quick Lock is active.

## Footnote Shortcut

When a shortcut is mapped to **Footnotes**, it opens the page-reference selector
(or a list fallback) while reading. If the current page has only one footnote,
CrossInk opens that referenced page directly.

The **Quick-return from Footnotes** setting controls whether the Power button
acts like Back after opening a footnote page. It appears under **Settings >
Controls > Power Button** only after assigning **Footnotes** to Power short/long
press or Back/Menu long press. See [Footnote Navigation](./user-guide.md#footnote-navigation)
for selecting references on the page.
