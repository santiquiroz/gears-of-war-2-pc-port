import csv

from tools.rip_histogram import (
    attribute,
    histogram,
    main,
    parse_map,
    read_modules,
    read_samples,
)


MAP_FIXTURE = """
 Preferred load address is 0000000140000000

 Address         Publics by Value              Rva+Base               Lib:Object
 0001:00000000       sub_zero                0000000000000000 f   zero.obj
 0001:00000100       sub_100                 0000000140010100 f   first.obj
 0001:00000200       ?Foo@Bar@@QEAAXXZ       0000000140010200 f i second.obj
 0001:00000200       ?Foo@Bar@@QEAAXXZ       0000000140010200 f i second.obj

 Static symbols
 0001:00000300       static_symbol           0000000140010300 f   static.obj
"""


def test_parse_map_fixture():
    preferred, symbols = parse_map(MAP_FIXTURE.splitlines())
    assert preferred == 0x140000000
    assert symbols == [
        (0x140010100, "sub_100"),
        (0x140010200, "?Foo@Bar@@QEAAXXZ"),
        (0x140010300, "static_symbol"),
    ]


def test_read_modules_and_samples():
    modules = read_modules([
        {"name": "gow2.exe", "base": "0x7FF600000000", "size": "4096"},
        {"name": "kernel32.dll", "base": "0x7FF700000000", "size": "8192"},
    ])
    samples = read_samples([
        {"rip": "0x7FF600001000"},
        {"rip": "0x7FF700001000"},
    ])
    assert modules[0] == ("gow2.exe", 0x7FF600000000, 4096)
    assert samples == [0x7FF600001000, 0x7FF700001000]


def test_attribute_in_symbol(tmp_path):
    symbols = [(0x140001000, "first"), (0x140001200, "second")]
    modules = [("gow2.exe", 0x7FF600000000, 0x100000)]
    assert attribute(
        0x7FF600001250,
        "gow2.exe",
        0x7FF600000000,
        0x140000000,
        symbols,
        modules,
    ) == "second"


def test_attribute_before_first_symbol():
    modules = [("gow2.exe", 0x7FF600000000, 0x100000)]
    assert attribute(
        0x7FF600001200,
        "gow2.exe",
        0x7FF600000000,
        0x140000000,
        [(0x140001300, "later")],
        modules,
    ) == "gow2.exe+0x1200"


def test_attribute_other_module_and_unknown():
    modules = [
        ("gow2.exe", 0x7FF600000000, 0x100000),
        ("engine.dll", 0x7FF700000000, 0x10000),
    ]
    assert attribute(0x7FF700001000, "gow2.exe", 0x7FF600000000, 0x140000000, [], modules) == "engine.dll"
    assert attribute(0x1234, "gow2.exe", 0x7FF600000000, 0x140000000, [], modules) == "<unknown>"


def test_histogram_order_and_percentages():
    result = histogram(["foo", "bar", "foo", "baz", "baz", "baz"])
    assert result == [
        ("baz", 3, 50.0),
        ("foo", 2, 100 * 2 / 6),
        ("bar", 1, 100 / 6),
    ]


def test_main_end_to_end(tmp_path, capsys):
    sample_dir = tmp_path / "samples"
    sample_dir.mkdir()
    map_file = tmp_path / "game.map"
    map_file.write_text(
        " Preferred load address is 0000000140000000\n"
        " 0001:00001000       first_symbol 0000000140001000 f i game.obj\n"
        " 0001:00002000       second_symbol 0000000140002000 f i game.obj\n",
        encoding="utf-8",
    )
    with (sample_dir / "modules.csv").open("w", newline="", encoding="utf-8") as handle:
        writer = csv.DictWriter(handle, fieldnames=["name", "base", "size"])
        writer.writeheader()
        writer.writerow({"name": "gow2.exe", "base": "0x7FF600000000", "size": "4096"})
        writer.writerow({"name": "engine.dll", "base": "0x7FF700000000", "size": "4096"})
    with (sample_dir / "samples.csv").open("w", newline="", encoding="utf-8") as handle:
        writer = csv.DictWriter(handle, fieldnames=["rip"])
        writer.writeheader()
        writer.writerows([
            {"rip": "0x7FF600001050"},
            {"rip": "0x7FF600001050"},
            {"rip": "0x7FF700001000"},
            {"rip": "0x1234"},
        ])

    assert main([str(map_file), str(sample_dir), "--top", "2"]) == 0
    output = capsys.readouterr().out
    assert "total samples: 4" in output
    assert "| 1 |" in (sample_dir / "histogram.md").read_text(encoding="utf-8")
