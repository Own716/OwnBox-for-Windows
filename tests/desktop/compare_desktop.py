"""Read-only desktop inventory. This does not execute handlers or check dynamic menus."""
from collections import Counter
from pathlib import Path
import argparse
import re
import xml.etree.ElementTree as ET

CONTROLS = {
    "QPushButton", "QToolButton", "QCheckBox", "QRadioButton", "QLineEdit",
    "QComboBox", "QSpinBox", "QDoubleSpinBox", "QSlider", "QTabWidget",
    "QTableView", "QTreeView", "QListWidget", "QPlainTextEdit", "QTextEdit",
    "QKeySequenceEdit", "QDialogButtonBox",
}


def inventory(root):
    forms = sorted((root / "include").rglob("*.ui"))

    def definitions(file, pattern):
        return Counter(re.findall(pattern, (root / file).read_text(encoding="utf-8")))

    # Checked-in Qt slots and field references also cover code behind the forms.
    # Count fields once per file. This does not exercise a slot at runtime.
    slots, fields = Counter(), Counter()
    for file in sorted((root / "src/ui").rglob("*.cpp")):
        code = file.read_text(encoding="utf-8").replace("Throne", "OwnBox")
        name = file.relative_to(root).as_posix()
        slots.update((name, slot) for slot in re.findall(r'\b(\w+::on_\w+)\s*\(', code))
        fields.update((name, field) for field in sorted(set(re.findall(r'\bui\w*\s*->\s*(\w+)', code))))

    return {
        "forms": Counter(p.relative_to(root).as_posix() for p in forms),
        "controls and actions": Counter(
            (p.relative_to(root).as_posix(), w.tag, w.get("class", ""), w.get("name"))
            for p in forms for w in ET.parse(p).iter()
            if w.tag == "action" or (w.tag == "widget" and w.get("class") in CONTROLS)
        ),
        "Qt slots by name": slots,
        "UI references by file": fields,
        "settings": definitions("src/database/SettingsSchema.cpp", r'\{\s*"(\w+)",'),
        "protocols": definitions("src/configs/common/Protocols.cpp", r'\.id\s*=\s*"([\w-]+)"'),
        "core RPCs": definitions("core/gen/libcore.proto", r'\brpc\s+(\w+)'),
    }


if __name__ == "__main__":
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument("reference", type=Path)
    reference = args.parse_args().reference
    local = Path(__file__).resolve().parents[2]
    baseline = inventory(reference)
    current = inventory(local)
    failed = False
    for label, expected in baseline.items():
        found = current[label]
        missing = expected - found
        failed |= not expected or bool(missing)
        print(f"{label}: {sum((expected & found).values())} of {sum(expected.values())} matched")
        for name in missing.elements():
            print("  missing", name)
        for name in (found - expected).elements():
            print("  extra", name)
    # In addition to the names, compare defaults, validators, effect flags,
    # protocol registrations and the RPC wire contract all the way to source.
    for file in ("include/database/SettingsValues.h", "src/database/SettingsSchema.cpp",
                 "src/configs/common/Protocols.cpp", "core/gen/libcore.proto"):
        expected = (reference / file).read_text(encoding="utf-8")
        for old, new in (("Throne", "OwnBox"), ("THRONE", "OWNBOX"), ("throne", "ownbox")):
            expected = expected.replace(old, new)
        found = (local / file).read_text(encoding="utf-8")
        if "profile_table_style" not in expected and "/database/" in file:
            found = "".join(line for line in found.splitlines(keepends=True) if "profile_table_style" not in line)
        matched = expected == found
        failed |= not matched
        print(file, "matched" if matched else "differs, review required")
    raise SystemExit(int(failed))
