#!/usr/bin/env python3
"""Launch TUNE Chart Studio from the public firmware project."""
import argparse
from pathlib import Path
from editor.project import MODES, Project
from editor.studio import Studio


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('midi', nargs='?', type=Path)
    parser.add_argument('--difficulty', choices=MODES, default='expert')
    parser.add_argument('--regenerate', action='store_true',
                        help='Recreate all three charts in memory from MIDI. Save explicitly to apply.')
    args = parser.parse_args()
    try:
        project = Project(args.midi or 0, regenerate=args.regenerate)
        Studio(project, MODES.index(args.difficulty)).run()
    except (ValueError, OSError, KeyError, IndexError) as e:
        parser.error(str(e))


if __name__ == '__main__':
    main()
