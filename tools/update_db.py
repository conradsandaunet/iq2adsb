#!/usr/bin/env python3
"""Downloads the tar1090-db aircraft database and splits it for the web page.

Writes web/db/<first 3 hex digits>.json with {"<last 3>": [registration,
type code, model]}, so the page only loads the small files it needs. Uses the
Python standard library only.

usage: update_db.py [aircraft.csv.gz]    (downloads when no file is given)
"""
import gzip
import json
import re
import shutil
import sys
import urllib.request
from pathlib import Path

URL = "https://github.com/wiedehopf/tar1090-db/raw/csv/aircraft.csv.gz"
OUT = Path(__file__).resolve().parent.parent / "web" / "db"


def tidy(model):
    """'BOEING 737-800' -> 'Boeing 737-800'. Words with digits are kept."""
    words = model.split()
    return " ".join(
        w.capitalize() if re.fullmatch(r"[A-Z]{4,}|DE", w) else w for w in words
    )


def main():
    if len(sys.argv) > 1:
        packed = Path(sys.argv[1]).read_bytes()
    else:
        print("downloading", URL)
        with urllib.request.urlopen(URL, timeout=60) as res:
            packed = res.read()

    shards = {}
    count = 0
    for line in gzip.decompress(packed).decode("utf-8", "replace").splitlines():
        # icao;registration;type;flags;model;...
        col = line.split(";")
        if len(col) < 5 or not re.fullmatch(r"[0-9A-Fa-f]{6}", col[0]):
            continue
        icao, reg, kind, model = col[0].lower(), col[1], col[2], tidy(col[4])
        if reg or kind:
            shards.setdefault(icao[:3], {})[icao[3:]] = [reg, kind, model]
            count += 1
    if count < 100000:
        sys.exit(f"only {count} aircraft found, keeping the old database")

    # Build next to the old database and swap, so a failure leaves it intact.
    tmp = OUT.with_name("db.tmp")
    shutil.rmtree(tmp, ignore_errors=True)
    tmp.mkdir(parents=True)
    for prefix, rows in shards.items():
        text = json.dumps(rows, ensure_ascii=False, separators=(",", ":"))
        (tmp / f"{prefix}.json").write_text(text, encoding="utf-8")
    shutil.rmtree(OUT, ignore_errors=True)
    tmp.rename(OUT)
    print(f"{count} aircraft in {len(shards)} files in {OUT}")


if __name__ == "__main__":
    main()
