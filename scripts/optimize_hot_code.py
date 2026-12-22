"""
PlatformIO pre: script: compile the reader's hot code for speed.

The Arduino core compiles everything with -Os. Environments that list this
script build the files below with -O2 instead: text drawing, fonts, the display
driver, page layout, and decompression. The rest stays at -Os, so the firmware
keeps room in its app partition: this list costs about 160 KB, so add to it only
code that runs for every letter, pixel, or byte. The C3 build has no room to spare
and does not use this script.
"""

import os

Import("env")  # noqa: F821

HOT_SOURCES = (
    "lib/EpdFont/EpdFont",
    "lib/EpdFont/FontDecompressor",
    "lib/Epub/Epub/ParsedText",
    "lib/Epub/Epub/Page.",
    "lib/Epub/Epub/blocks/",
    "lib/Epub/Epub/hyphenation/",
    "lib/Epub/Epub/parsers/ChapterHtmlSlimParser",
    "lib/GfxRenderer/",
    "lib/InflateReader/",
    "lib/MiniBidi/",
    "lib/Utf8/",
    "lib/expat/",
    "lib/ScalableFont/HalScalableFont",
    "lib/hal/HalStorage",
    "lib/miniz/",
    "lib/uzlib/",
    "freeink-sdk/libs/display/FreeInkDisplay/",
    "freeink-sdk/libs/font/FreeInkFont/",
    "/JPEGDEC/src/",
    "/PNGdec/src/",
    "/SdFat/src/",
)


def optimize_for_speed(env, node):
    if not hasattr(node, "srcnode"):
        return node  # Another script already set this file's compile options.
    path = "/" + node.srcnode().get_path().replace(os.sep, "/")
    if not any(("/" + hot.lstrip("/")) in path for hot in HOT_SOURCES):
        return node
    # The last -O flag wins, so the framework's -Os can stay in the list.
    return env.Object(node, CCFLAGS=env["CCFLAGS"] + ["-O2"])


env.AddBuildMiddleware(optimize_for_speed)  # noqa: F821
