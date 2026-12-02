"""Checks that every normative statement has a test or a reason it does not apply.

For each version, every ID in ids-<version>.txt must appear in exactly one row of the
<version>-*.md tables. A row says "tested" or "n/a: <reason>". A "tested" ID must appear
in the name of a TEST_CASE whose name starts with that version. A "n/a" ID must not.

Run from the repository root: python3 tests/spec/coverage/check.py
"""

import glob
import os
import re
import sys

ROOT = os.path.dirname(os.path.abspath(__file__))
TESTS = os.path.dirname(os.path.dirname(ROOT))
PREFIX = {"v5": "v5 ", "v311": "v3.1.1 "}


def tested_ids(version):
    ids = set()
    for path in glob.glob(os.path.join(TESTS, "**", "*.cpp"), recursive=True):
        text = open(path, encoding="utf-8").read()
        for name in re.findall(r'TEST_CASE\(\s*((?:"(?:[^"\\]|\\.)*"\s*)+)', text):
            joined = "".join(re.findall(r'"((?:[^"\\]|\\.)*)"', name))
            if joined.startswith(PREFIX[version]):
                ids.update(re.findall(r"\[(MQTT-[0-9.]+-[0-9]+)\]", joined))
    return ids


def coverage_rows(version):
    rows = {}
    problems = []
    for path in sorted(glob.glob(os.path.join(ROOT, version + "-*.md"))):
        for line in open(path, encoding="utf-8"):
            match = re.match(r"\|\s*(MQTT-[0-9.]+-[0-9]+)\s*\|\s*([^|]*?)\s*\|", line)
            if not match:
                continue
            statement, status = match.groups()
            if statement in rows:
                problems.append(f"{version}: {statement} has more than one row")
            rows[statement] = status
    return rows, problems


def main():
    failed = False
    for version in ("v5", "v311"):
        ids = [line.strip() for line in open(os.path.join(ROOT, f"ids-{version}.txt")) if line.strip()]
        rows, problems = coverage_rows(version)
        tested = tested_ids(version)
        for statement in ids:
            status = rows.get(statement)
            if status is None:
                problems.append(f"{version}: {statement} has no coverage row")
            elif status == "tested" and statement not in tested:
                problems.append(f"{version}: {statement} says tested, but no test names it")
            elif status.startswith("n/a") and statement in tested:
                problems.append(f"{version}: {statement} says n/a, but a test names it")
            elif status != "tested" and not status.startswith("n/a: "):
                problems.append(f"{version}: {statement} has an unknown status '{status}'")
        for statement in sorted(set(rows) - set(ids)):
            problems.append(f"{version}: {statement} is not a statement ID in ids-{version}.txt")
        for problem in problems:
            print(problem)
        failed = failed or bool(problems)
        print(f"{version}: {len(ids)} statements, {sum(1 for s in ids if rows.get(s) == 'tested')} tested, "
              f"{sum(1 for s in ids if (rows.get(s) or '').startswith('n/a'))} not applicable")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
