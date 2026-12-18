#!/bin/sh
set -eu
cd "$(dirname "$0")"
export PYTHONUTF8=1
if ! command -v python3 >/dev/null; then echo 'Install Python 3.12 first.'; exit 1; fi
if [ ! -x .venv/bin/python ]; then python3 -m venv .venv; fi
if ! .venv/bin/python -c 'import pygame, numpy' >/dev/null 2>&1; then
  .venv/bin/python -m pip install --only-binary=:all: -r editor/requirements.txt
fi
exec .venv/bin/python -B chart_editor.py "$@"
