"""Read-only aggregate counts for Stellaris text saves. Does not extract files."""
import argparse
import csv
from pathlib import Path
import re
import sys
from zipfile import ZipFile


def stats(path):
    with ZipFile(path) as archive:
        meta = archive.read("meta").decode("utf-8-sig")
        state = archive.read("gamestate")
    row = {k: re.search(rf'(?m)^{k}="([^"]+)"', meta)[1] for k in ("version", "date")}
    sections = {}
    for match in re.finditer(rb"(?m)^(country|ships|fleet|army|leaders|pop_groups|galactic_object)=\s*\{\s*\n", state):
        end = state.index(b"\n}", match.end())
        key = match[1].decode()
        sections[key] = state[match.end():end]
        row[key] = len(re.findall(rb"(?m)^\t\d+=\s*\{", sections[key]))
    if len(sections) != 7:
        raise ValueError("Unsupported gamestate layout (expected Stellaris 4.4–4.6 text)")
    groups = re.findall(rb"(?ms)^\t\ttech_status=\s*\{(.*?)^\t\t\}", sections["country"])
    if not groups or len(groups) != row["country"]:
        raise ValueError("Could not match country technology blocks")
    pairs = [re.findall(rb'technology="([^"\n]+)"\s+level=(\d+)', block) for block in groups]
    levels = [int(value) for group in pairs for _, value in group]
    if not levels:
        raise ValueError("No technology levels found")
    row.update(tech_entries=len(levels), unique_country_tech=sum(len(dict(g)) for g in pairs),
               level_sum=sum(levels), max_level=max(levels), multi_level=sum(v>1 for v in levels))
    return row


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("saves", nargs="+", type=Path)
    rows = [stats(p) for p in parser.parse_args().saves]
    writer = csv.DictWriter(sys.stdout, fieldnames=list(rows[0]))
    writer.writeheader()
    writer.writerows(sorted(rows, key=lambda r: r["date"]))
