import argparse
import bisect
import csv
import re
from pathlib import Path
from typing import Iterable


SECTION_TOKEN = re.compile(r"^[0-9a-fA-F]{4}:[0-9a-fA-F]{8}$")
HEX16 = re.compile(r"^[0-9a-fA-F]{16}$")
PREFERRED = re.compile(r"\bPreferred load address is ([0-9a-fA-F]{16})")


def parse_map(lines: Iterable[str]) -> tuple[int, list[tuple[int, str]]]:
    preferred_base = 0
    symbols = []
    seen = set()

    for line in lines:
        if isinstance(line, bytes):
            line = line.decode("utf-8", "replace")
        match = PREFERRED.search(line)
        if match:
            preferred_base = int(match.group(1), 16)

        parts = line.strip().split()
        if len(parts) < 3:
            continue
        if not SECTION_TOKEN.match(parts[0]) or not HEX16.match(parts[2]):
            continue
        address = int(parts[2], 16)
        if address == 0:
            continue
        name = parts[1]
        key = (address, name)
        if key not in seen:
            seen.add(key)
            symbols.append((address, name))

    symbols.sort(key=lambda item: item[0])
    return preferred_base, symbols


def read_modules(rows) -> list[tuple[str, int, int]]:
    modules = []
    for row in rows:
        if isinstance(row, dict):
            name = str(row["name"])
            base = int(str(row["base"]), 16)
            size = int(str(row["size"]))
        else:
            name, base_text, size_text = row
            base = int(str(base_text), 16)
            size = int(str(size_text))
        modules.append((name, base, size))
    return modules


def read_samples(rows) -> list[int]:
    samples = []
    for row in rows:
        if isinstance(row, dict):
            value = row["rip"]
        elif isinstance(row, (tuple, list)):
            value = row[0]
        else:
            value = row
        value = str(value).strip()
        if value:
            samples.append(int(value, 16))
    return samples


def attribute(
    rip: int,
    exe_name: str,
    exe_base: int,
    preferred_base: int,
    symbols: list[tuple[int, str]],
    modules: list[tuple[str, int, int]],
) -> str:
    exe_name = exe_name or "gow2.exe"

    for name, base, size in modules:
        if name.lower() == exe_name.lower():
            module_base = exe_base if exe_base else base
            if module_base <= rip < module_base + size:
                preferred_address = rip - module_base + preferred_base
                index = bisect.bisect_right(
                    symbols,
                    preferred_address,
                    key=lambda symbol: symbol[0],
                ) - 1
                if index >= 0:
                    return symbols[index][1]
                rva = preferred_address - preferred_base
                return "{}+0x{:X}".format(exe_name, rva)

    for name, base, size in modules:
        if base <= rip < base + size:
            return name
    return "<unknown>"


def histogram(names: list[str]) -> list[tuple[str, int, float]]:
    counts = {}
    for name in names:
        counts[name] = counts.get(name, 0) + 1
    total = sum(counts.values())
    rows = [
        (name, count, (count * 100.0 / total if total else 0.0))
        for name, count in counts.items()
    ]
    return sorted(rows, key=lambda row: (-row[1], row[0]))


def format_table(rows: list[tuple[str, int, float]]) -> list[str]:
    lines = ["rank  percent  count  name", "----  -------  -----  ----"]
    for rank, (name, count, percent) in enumerate(rows, 1):
        lines.append("{0:>4}  {1:>6.1f}%  {2:>5}  {3}".format(rank, percent, count, name))
    return lines


def read_map(map_file: str) -> tuple[int, list[tuple[int, str]]]:
    lines = Path(map_file).read_text(encoding="utf-8", errors="replace").splitlines()
    return parse_map(lines)


def read_sample_files(sample_dir: Path) -> tuple[list[tuple[str, int, int]], list[int]]:
    sample_dir = Path(sample_dir)
    with (sample_dir / "modules.csv").open("r", newline="", encoding="utf-8") as handle:
        modules = read_modules(csv.DictReader(handle))
    with (sample_dir / "samples.csv").open("r", newline="", encoding="utf-8") as handle:
        samples = read_samples(csv.DictReader(handle))
    return modules, samples


def find_exe_base(modules: list[tuple[str, int, int]], exe_name: str) -> int:
    for name, base, size in modules:
        if name.lower() == exe_name.lower():
            return base
    return 0


def attribute_samples(
    samples: list[int],
    exe_name: str,
    exe_base: int,
    preferred_base: int,
    symbols: list[tuple[int, str]],
    modules: list[tuple[str, int, int]],
) -> list[str]:
    return [
        attribute(rip, exe_name, exe_base, preferred_base, symbols, modules)
        for rip in samples
    ]


def write_markdown(sample_dir: Path, rows: list[tuple[str, int, float]]) -> None:
    markdown = [
        "| rank | percent | count | name |",
        "|---:|---:|---:|---|",
    ]
    for rank, (name, count, percent) in enumerate(rows, 1):
        markdown.append("| {} | {:.1f}% | {} | {} |".format(rank, percent, count, name))
    (sample_dir / "histogram.md").write_text("\n".join(markdown) + "\n", encoding="utf-8")


def print_report(total: int, rows: list[tuple[str, int, float]]) -> None:
    print("total samples: {}".format(total))
    for line in format_table(rows):
        print(line)


def parse_args(argv=None):
    parser = argparse.ArgumentParser()
    parser.add_argument("map_file")
    parser.add_argument("sample_dir")
    parser.add_argument("--top", type=int, default=40)
    args = parser.parse_args(argv)
    if args.top < 0:
        parser.error("--top must be zero or greater")
    return args


def main(argv=None) -> int:
    args = parse_args(argv)
    preferred_base, symbols = read_map(args.map_file)
    sample_dir = Path(args.sample_dir)
    modules, samples = read_sample_files(sample_dir)
    exe_name = "gow2.exe"
    exe_base = find_exe_base(modules, exe_name)
    names = attribute_samples(samples, exe_name, exe_base, preferred_base, symbols, modules)
    rows = histogram(names)[:args.top]
    print_report(len(samples), rows)
    write_markdown(sample_dir, rows)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
