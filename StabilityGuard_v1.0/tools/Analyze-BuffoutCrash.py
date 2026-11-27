#!/usr/bin/env python3
"""Read-only first-pass parser for Buffout 4 crash logs. No game files are modified."""
import argparse
import re
from pathlib import Path


def section(text: str, start: str, end_markers: tuple[str, ...]) -> str:
    i = text.find(start)
    if i < 0:
        return ""
    j = len(text)
    for marker in end_markers:
        k = text.find(marker, i + len(start))
        if k >= 0:
            j = min(j, k)
    return text[i:j].strip()


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("log", type=Path, help="Path to a Buffout 4 crash-*.log")
    args = ap.parse_args()
    if not args.log.is_file():
        ap.error(f"File not found: {args.log}")
    text = args.log.read_text(encoding="utf-8", errors="replace")
    lines = text.splitlines()
    print("Stability Guard - Buffout 4 first-pass report")
    print(f"File: {args.log.resolve()}")
    for label, pattern in (
        ("Game runtime", r"^Fallout 4 v[^\r\n]+"),
        ("Buffout version", r"^Buffout 4 v[^\r\n]+"),
        ("Exception", r'^Unhandled exception "[^\r\n]+'),
        ("System memory", r"^\s*PHYSICAL MEMORY: [^\r\n]+"),
    ):
        match = re.search(pattern, text, re.MULTILINE)
        print(f"{label}: {match.group(0) if match else 'not found'}")

    callstack = section(text, "PROBABLE CALL STACK:", ("REGISTERS:", "STACK:"))
    print("\n--- Probable call stack ---")
    print(callstack or "Not found")

    regs = section(text, "REGISTERS:", ("STACK:", "MODULES:", "PLUGINS:", "F4SE PLUGINS:"))
    print("\n--- Registers ---")
    print(regs or "Not found")

    indicators = []
    for token, description in (
        ("hknpBSWorld", "Havok world symbol appears in the crash log"),
        ("bhkWorldM", "Bethesda Havok world symbol appears in the crash log"),
        ("hknpDynamicSpaceSplitter", "Havok dynamic-space-splitter symbol appears in the crash log"),
        ("EXCEPTION_ACCESS_VIOLATION", "Access violation exception reported"),
    ):
        if token.lower() in text.lower():
            indicators.append(description)
    print("\n--- Signature indicators (not root-cause proof) ---")
    print("\n".join(f"- {x}" for x in indicators) if indicators else "No configured indicators found")

    print("\nInterpretation limit: this parser extracts evidence only. A symbol or loaded DLL does not prove that a mod caused the crash.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
