"""Build a 快 icon for the Windows input indicator."""

import argparse
from pathlib import Path
import struct


# A compact wordmark on a 16-by-16 grid, drawn with margins for contrast.
WORDMARK = (
    "                ",
    "                ",
    "   #     #      ",
    "   #     #      ",
    "   # # #####    ",
    " # # #   #  #   ",
    " # #     #  #   ",
    " # #     #  #   ",
    "   #  ########  ",
    "   #     #      ",
    "   #    # #     ",
    "   #    # #     ",
    "   #   #   #    ",
    "   #  #     ##  ",
    "                ",
    "                ",
)


def icon_image(size):
    ink = {
        (x, y)
        for y in range(size)
        for x in range(size)
        if WORDMARK[y * 16 // size][x * 16 // size] == "#"
    }
    outline_width = max(1, (size + 8) // 24)
    outline = {
        (x + dx, y + dy)
        for x, y in ink
        for dx in range(-outline_width, outline_width + 1)
        for dy in range(-outline_width, outline_width + 1)
        if abs(dx) + abs(dy) <= outline_width
    }

    pixels = bytearray()
    mask = bytearray()
    mask_stride = (size + 31) // 32 * 4
    for y in reversed(range(size)):
        row = bytearray(mask_stride)
        for x in range(size):
            if (x, y) in ink:
                pixels.extend((255, 255, 255, 255))
            elif (x, y) in outline:
                pixels.extend((0, 0, 0, 255))
            else:
                pixels.extend((0, 0, 0, 0))
                row[x // 8] |= 0x80 >> (x % 8)
        mask.extend(row)
    return struct.pack("<IiiHHIIiiII", 40, size, size * 2, 1, 32, 0, len(pixels), 0, 0, 0, 0) + pixels + mask


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    output = parser.parse_args().output
    sizes = (16, 20, 24, 32, 40, 48, 64)
    header = bytearray(struct.pack("<HHH", 0, 1, len(sizes)))
    images = bytearray()
    for size in sizes:
        entry = icon_image(size)
        header.extend(struct.pack("<BBBBHHII", size, size, 0, 0, 1, 32, len(entry),
                                  6 + 16 * len(sizes) + len(images)))
        images.extend(entry)
    output.write_bytes(header + images)


if __name__ == "__main__":
    main()
