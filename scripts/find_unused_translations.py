#!/usr/bin/env python3
"""
Find unused translation strings in .po files by checking if they appear in source files.
"""

import re
import sys
from pathlib import Path
from typing import Set, Dict, List

def extract_msgids(po_file: Path) -> Dict[str, List[str]]:
    """Extract all msgid entries from a .po file, with their location comments."""
    msgids = {}
    current_msgid = None
    current_locations = []
    in_obsolete = False

    with open(po_file, 'r', encoding='utf-8') as f:
        for line in f:
            line = line.strip()

            # Skip obsolete entries (commented out with #~)
            if line.startswith('#~'):
                in_obsolete = True
                continue
            elif line.startswith('#') or line.startswith('msgstr') or not line:
                in_obsolete = False

            if in_obsolete:
                continue

            # Extract location comments
            if line.startswith('#:'):
                locations = line[2:].strip().split()
                current_locations.extend(locations)

            # Extract msgid
            if line.startswith('msgid "'):
                # Handle single-line msgid
                match = re.match(r'msgid "(.*)"', line)
                if match:
                    msgid_content = match.group(1)
                    if msgid_content and msgid_content != '':  # Skip empty msgid at file header
                        current_msgid = msgid_content

            # Handle multi-line msgid continuation
            elif current_msgid is not None and line.startswith('"') and not line.startswith('msgstr'):
                match = re.match(r'"(.*)"', line)
                if match:
                    current_msgid += match.group(1)

            # When we hit msgstr, save the current msgid
            elif line.startswith('msgstr') and current_msgid:
                msgids[current_msgid] = current_locations.copy()
                current_msgid = None
                current_locations = []

            # Handle msgctxt (context) - reset on new entry
            elif line.startswith('msgctxt'):
                current_msgid = None

    return msgids

def search_in_files(search_paths: List[Path], msgid: str) -> bool:
    """Search for a msgid string in the given files."""
    # Escape special regex characters in the msgid for literal search
    # We need to handle various formats:
    # - In .blp/.ui files: <property name="label" translatable="yes">text</property>
    # - In .c files: _("text"), gettext("text"), N_("text")
    # - In .xml files: <_summary>text</_summary> or translatable="yes">text</
    # - In .desktop.in files: Name=text, Comment=text

    escaped_msgid = re.escape(msgid)

    for file_path in search_paths:
        if not file_path.exists():
            continue

        try:
            with open(file_path, 'r', encoding='utf-8', errors='ignore') as f:
                content = f.read()

                # Direct literal search first (most common)
                if msgid in content:
                    return True

                # Try unescaped versions with common escape sequences
                # Check for msgid with escaped quotes
                if msgid.replace('\\"', '"') in content:
                    return True
                if msgid.replace('"', '\\"') in content:
                    return True

        except Exception as e:
            print(f"Warning: Could not read {file_path}: {e}", file=sys.stderr)

    return False

def main():
    repo_root = Path(__file__).parent
    po_dir = repo_root / 'po'

    # Read POTFILES.in to get the list of source files
    potfiles_path = po_dir / 'POTFILES.in'
    if not potfiles_path.exists():
        print(f"Error: {potfiles_path} not found", file=sys.stderr)
        return 1

    source_files = []
    with open(potfiles_path, 'r') as f:
        for line in f:
            line = line.strip()
            if line and not line.startswith('#'):
                source_files.append(repo_root / line)

    print(f"Checking {len(source_files)} source files for unused translations...")

    # Pick one .po file to analyze (they should all have the same msgids)
    po_file = po_dir / 'bg.po'
    if not po_file.exists():
        po_file = list(po_dir.glob('*.po'))[0]

    print(f"Analyzing {po_file.name}...")

    # Extract all msgids
    msgids = extract_msgids(po_file)
    print(f"Found {len(msgids)} translatable strings")

    # Check each msgid
    unused = []
    used_count = 0

    for i, (msgid, locations) in enumerate(msgids.items(), 1):
        if i % 50 == 0:
            print(f"Progress: {i}/{len(msgids)}...", file=sys.stderr)

        # First check the documented locations from the #: comments
        if locations:
            location_files = []
            for loc in locations:
                # loc format is like "src/bz-window.blp:5"
                file_part = loc.split(':')[0]
                location_files.append(repo_root / file_part)

            if search_in_files(location_files, msgid):
                used_count += 1
                continue

        # If not found in documented locations, search all source files
        if not search_in_files(source_files, msgid):
            unused.append((msgid, locations))

    print(f"\n{'='*80}")
    print(f"SUMMARY")
    print(f"{'='*80}")
    print(f"Total translatable strings: {len(msgids)}")
    print(f"Used strings: {used_count}")
    print(f"Unused strings: {len(unused)}")
    print(f"{'='*80}\n")

    if unused:
        print("Unused translation strings:\n")
        for msgid, locations in sorted(unused):
            print(f"  • \"{msgid}\"")
            if locations:
                print(f"    Originally from: {', '.join(locations)}")
            print()
    else:
        print("All translation strings are in use!")

    return 0

if __name__ == '__main__':
    sys.exit(main())
