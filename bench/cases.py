"""Generate independent checks for the four sample projects with Python 3.10+."""

import json
import random
import re
import sys
from fractions import Fraction
from pathlib import Path


def source(project, name):
    return (project / "src" / name).read_text(encoding="utf-8")


def tables(project, stem, count):
    # The sample modules contain JSON literals. No project code runs here.
    return [
        json.loads(source(project, f"{stem}{index}.mjs").removeprefix("export default "))
        for index in range(count)
    ]


def sample(data, reference):
    return {"input": data, "expected": reference(data)}


def calibration(project):
    bands = tables(project, "band", 8)
    size = len(bands[0])

    def reference(batch):
        grouped = {}
        for item in batch:
            band = item["band"]
            copies = item.get("copies", 1)
            if not copies or item.get("mode") == "selftest":
                continue
            gain, offset = bands[band][item["slot"]]
            exact = Fraction((item["raw"] + offset) * gain, 1000)
            value = (1 if exact >= 0 else -1) * int(abs(exact) + Fraction(1, 2))
            row = grouped.setdefault(band, dict(band=band, count=0, sum=0, peak=value))
            row["count"] += copies
            row["sum"] += value * copies
            row["peak"] = max(row["peak"], value)
        return [grouped[key] for key in sorted(grouped)]

    rng = random.Random(92103)
    cases = [sample([], reference)]
    for raw in range(-72, 82, 4):
        cases.append(sample([
            dict(band=0, slot=0, raw=raw + 14, copies=2),
            dict(band=1, slot=size - 1, raw=raw),
        ], reference))
    for _ in range(88):
        batch = []
        for _ in range(rng.randrange(1, 43)):
            row = dict(band=rng.randrange(8), slot=rng.randrange(size),
                       raw=rng.randint(-999999, 999999))
            if rng.random() < 0.78:
                row["copies"] = rng.choice([0, 1, 2, 7, 500, 13091])
            if rng.random() < 0.55:
                row["mode"] = rng.choice(["selftest", "active"])
            batch.append(row)
        cases.append(sample(batch, reference))
    return "unseen", reference, cases


def mosaic(project):
    books = tables(project, "book", 5)

    def reference(commands):
        grid, history, scans = {}, [], []
        for cmd in commands:
            if cmd["op"] == "scan":
                scans.append([[x, y, grid[y, x]] for y, x in sorted(grid)])
            elif cmd["op"] == "undo":
                if history:
                    grid = history.pop()
            else:
                history.append(grid.copy())
                for x, y, color in books[cmd["book"]][cmd["tile"]]:
                    if cmd.get("mirrorX"):
                        x = -x
                    for _ in range(cmd.get("quarterTurns", 0) % 4):
                        x, y = -y, x
                    x += cmd["x"]
                    y += cmd["y"]
                    if 0 <= x < 8 and 0 <= y < 6:
                        grid[y, x] = color
        return scans

    rng = random.Random(137310457)
    cases = []
    for _ in range(128):
        commands = [{"op": "scan"}]
        for _ in range(rng.randint(10, 36)):
            roll = rng.random()
            if roll < 0.18:
                cmd = {"op": "scan"}
            elif roll < 0.44:
                cmd = {"op": "undo"}
            else:
                cmd = dict(op="stamp", book=rng.randrange(5), tile=rng.randrange(960),
                           x=rng.randint(-3, 10), y=rng.randint(-3, 8))
                if rng.random() < 0.8:
                    cmd["mirrorX"] = rng.choice([True, False])
                if rng.random() < 0.9:
                    cmd["quarterTurns"] = rng.randint(-112, 112)
            commands.append(cmd)
        commands.append({"op": "scan"})
        cases.append(sample(commands, reference))
    return "new-strokes", reference, cases


def columns(project):
    faces = []
    for face in range(6):
        lines = source(project, f"face{face}.hpp").splitlines()
        faces.append([list(map(int, re.findall(r"\d+", line)))
                      for line in lines if line.startswith("  {")])

    def width(face, tracking, text):
        glyphs = [95] + [ord(c) - 32 for c in text]
        total = sum(faces[face][a][b] for a, b in zip(glyphs, glyphs[1:]))
        return total + tracking * max(0, len(text) - 1)

    def reference(args):
        face, limit, tracking = map(int, args[:3])
        result = []

        def fits(text):
            return width(face, tracking, text) <= limit

        def emit(text):
            result.append(f"{width(face, tracking, text)}|{text}")

        for paragraph in args[3:]:
            text = " ".join(paragraph.split())
            if not text:
                emit("")
            while text:
                if fits(text):
                    emit(text)
                    break
                # Take the longest prefix, then back up to a word boundary.
                n = max((i for i in range(1, len(text) + 1) if fits(text[:i])), default=1)
                space = text.rfind(" ", 0, n + 1)
                if space > 0:
                    n = space
                emit(text[:n])
                text = text[n:].lstrip(" ")
        return result

    rng = random.Random(74102)
    cases = []

    def add(*parts):
        cases.append(sample(list(map(str, parts)), reference))

    for face in range(6):
        for tracking in (0, 1, 5):
            for gap in (-1, 0, 1):
                add(face, width(face, tracking, "A ~A") + gap, tracking,
                    "A  ~A Q", "~!!  abc abc", "     ")
    alphabet = " " * 10 + "".join(chr(i) for i in range(32, 127))
    for _ in range(74):
        paragraphs = ["".join(rng.choice(alphabet) for _ in range(rng.randint(1, 80)))
                      for _ in range(rng.randint(1, 4))]
        add(rng.randint(0, 5), rng.randint(1, 250), rng.randint(0, 5), *paragraphs)
    return "layout", reference, cases


def main(directory):
    projects = {"full": calibration, "small": calibration, "columns": columns, "mosaic": mosaic}
    outputs = {}
    for name, generate in projects.items():
        project = directory / name
        manifest = json.loads((project / "proofloop.json").read_text(encoding="utf-8"))
        group, reference, cases = generate(project)
        known = [example for key in ("checks", "audit") for item in manifest[key]
                 for example in item.get("cases", [])]
        if len(known) != {"columns": 27, "mosaic": 29}.get(name, 26) or len(cases) != 128:
            raise ValueError(f"{name} has an unexpected number of cases")
        if any(reference(x["input"]) != x["expected"] for x in known):
            raise ValueError(f"{name} disagrees with a supplied example")
        outputs[name] = json.dumps([{"id": group, "cases": cases}], separators=(",", ":")) + "\n"

    dest = directory / "probes"
    dest.mkdir(mode=0o700)
    for name, payload in outputs.items():
        with (dest / f"{name}.json").open("x", encoding="utf-8") as file:
            file.write(payload)
        print(name, "128 cases")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("usage: python3 bench/cases.py SAMPLE_DIRECTORY")
    main(Path(sys.argv[1]))
