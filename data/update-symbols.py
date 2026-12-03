"""Refresh the generated end of symbols.tsv from the official Unicode 18.0 files.

Run with the path to a directory containing UnicodeData.txt, Blocks.txt,
Scripts.txt, ScriptExtensions.txt, DerivedCoreProperties.txt and emoji-test.txt.
The first five are from https://www.unicode.org/Public/18.0.0/ucd/ and the
last from https://www.unicode.org/Public/18.0.0/emoji/. No build-time download.
"""

import argparse
from collections import defaultdict
from pathlib import Path


MARKER = "# BEGIN generated Unicode catalog"
RESERVED = {0xAB, 0xBB, 0x2039, 0x203A}
COLORS = ("red", "orange", "yellow", "green", "blue", "purple", "brown", "black", "white")


def properties(path):
    for line in path.read_text(encoding="utf-8").splitlines():
        values = line.partition("#")[0].strip().split(";")
        if len(values) < 2:
            continue
        limits = values[0].strip().split("..")
        yield range(int(limits[0], 16), int(limits[-1], 16) + 1), values[1].strip()


def symbol_theme(block, category):
    if "Arrow" in block:
        return "Arrows"
    if category == "Sm" or "Math" in block or "Operator" in block:
        return "Mathematics and logic"
    if "Music" in block:
        return "Music"
    if "Chess" in block or "Playing Cards" in block or "Tile" in block:
        return "Games"
    if "Box Drawing" in block or "Block Elements" in block or "Geometric" in block:
        return "Geometry"
    if "Braille" in block:
        return "Braille patterns"
    if category.startswith("M"):
        return "Combining marks"
    if category.startswith("L"):
        return "Letters and letterlike symbols"
    if category.startswith("N"):
        return "Numbers and fractions"
    if category.startswith("P"):
        return "Punctuation"
    if category == "Sc":
        return "Currency"
    if category == "Zs":
        return "Spacing"
    if "Technical" in block or "Computing" in block or "Control Pictures" in block:
        return "Technical and computing symbols"
    return "Additional symbols and ornaments"


def update(source):
    catalog = Path(__file__).with_name("symbols.tsv")
    curated = catalog.read_text(encoding="utf-8").partition(MARKER)[0].rstrip()
    seen = {line.partition("\t")[0] for line in curated.splitlines() if line and line[0] not in "@#"}
    allowed = set()
    for points, script in properties(source / "Scripts.txt"):
        if script in {"Common", "Latin", "Inherited", "Braille"}:
            allowed.update(points)
    for points, scripts in properties(source / "ScriptExtensions.txt"):
        if not {"Latn", "Zyyy", "Zinh", "Brai"}.intersection(scripts.split()):
            allowed.difference_update(points)
    graphic = allowed - RESERVED
    for points, prop in properties(source / "DerivedCoreProperties.txt"):
        if prop == "Default_Ignorable_Code_Point":
            graphic.difference_update(points)
    blocks = {point: block for points, block in properties(source / "Blocks.txt") for point in points if point in graphic}
    names = {}
    categories = {}
    for line in (source / "UnicodeData.txt").read_text(encoding="utf-8").splitlines():
        code, name, category, _, _, decomposition, *_ = line.split(";")
        point = int(code, 16)
        if point not in graphic or name.startswith("<") or category[0] == "C" or category in {"Zl", "Zp"}:
            continue
        pieces = [int(token, 16) for token in decomposition.split() if not token.startswith("<")]
        if any(piece not in allowed for piece in pieces):
            continue  # E.g. a squared ideograph or a styled letter from another script.
        names[point], categories[point] = name, category

    groups = defaultdict(list)

    def add(group, code, name, label="", aliases=""):
        if code not in seen:
            seen.add(code)
            groups[group].append("\t".join((code, name, label, aliases)).rstrip("\t"))

    emoji = (source / "emoji-test.txt").read_text(encoding="utf-8")
    if "# Version: 18.0\n" not in emoji:
        raise ValueError("Expected Emoji 18.0")
    for line in emoji.splitlines():
        if line.startswith("# group: "):
            group = "Emoji — " + line.removeprefix("# group: ")
        elif line.startswith("# subgroup: "):
            subgroup = line.removeprefix("# subgroup: ").replace("-", " ")
        elif line and line[0] != "#":
            data, _, description = line.partition("#")
            code, status = (field.strip() for field in data.split(";"))
            if status not in {"fully-qualified", "component"}:
                continue
            points = [int(token, 16) for token in code.split()]
            if points[0] not in names:
                continue
            label = description.strip().split(maxsplit=2)[2]
            aliases = [subgroup]
            for color in COLORS:
                if label in {color + " circle", "large " + color + " circle"}:
                    aliases.extend([color + " dot", color + " spot", "colored dot"])
            name = names[points[0]] if len(points) == 1 else label
            add(group, code, name, label[0].upper() + label[1:], "|".join(aliases))

    for point, name in names.items():
        block = blocks[point]
        add(symbol_theme(block, categories[point]), f"{point:04X}", name, aliases=block)

    lines = [curated, "", MARKER, "# Generated by update-symbols.py from Unicode's UCD and Emoji 18.0.",
             "# Multi-character emoji use space-separated hexadecimal code points.",
             "# Copyright © 1991–2026 Unicode, Inc. Distributed under Unicode License v3 (unicode-LICENSE.txt)."]
    for group, rows in groups.items():
        lines.extend(("", "@" + group, *rows))
    catalog.write_text("\n".join(lines) + "\n", encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    update(parser.parse_args().source)
