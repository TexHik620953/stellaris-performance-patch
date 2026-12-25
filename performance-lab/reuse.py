"""Count potential shared inputs, never assume equal final stats. Text saves only."""
import argparse
from collections import Counter
from pathlib import Path
import re
from zipfile import ZipFile


def objects(state, section):
    start = state.index(b"\n"+section+b"=\n{\n")
    end = state.index(b"\n}", start)
    for m in re.finditer(rb"(?ms)^\t[0-9]+=\s*\{(.*?)^\t\}", state[start:end]):
        yield m[1]


def analyze(path):
    with ZipFile(path) as z:
        state = z.read("gamestate").replace(b"\r\n", b"\n")
    counts = {key:Counter() for key in ("army_base","army_colony","ship_design","ship_fleet")}
    missing = Counter()
    for body in objects(state, b"army"):
        fields = dict(re.findall(rb'(?m)^\t\t(owner|type|species|colony)=([^\n]+)', body))
        if not all(k in fields for k in (b"owner",b"type",b"species")):
            missing["army_base"] += 1
            missing["army_colony"] += 1
            continue
        key = (fields[b"owner"],fields[b"type"],fields[b"species"])
        counts["army_base"][key] += 1
        if b"colony" in fields:
            counts["army_colony"][key+(fields[b"colony"],)] += 1
        else:
            missing["army_colony"] += 1
    for body in objects(state, b"ships"):
        design = re.search(rb"(?ms)^\t\tship_design_implementation=\s*\{(.*?)^\t\t\}",body)
        fleet = re.search(rb"(?m)^\t\tfleet=(\d+)",body)
        if not design or not fleet:
            missing["ship_design"] += 1
            missing["ship_fleet"] += 1
            continue
        key = design[1].strip()
        counts["ship_design"][key] += 1
        counts["ship_fleet"][key,fleet[1]] += 1
    if not counts["army_base"] or not counts["ship_design"]:
        raise ValueError("No matching records; check the version and save format")
    for label,c in counts.items():
        print(f"{label}: objects={sum(c.values())}, keys={len(c)}, "
              f"largest_group={max(c.values(), default=0)}, skipped={missing[label]}")


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("save",type=Path)
    analyze(p.parse_args().save)
