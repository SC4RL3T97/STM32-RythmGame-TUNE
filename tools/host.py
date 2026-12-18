"""Arguments shared by the firmware build and the desktop game."""
import os
import shutil

WINDOWS = os.name == 'nt'
CC = shutil.which('clang') or 'clang'
EXE = '.exe' if WINDOWS else ''
LIB = 'game.dll' if WINDOWS else 'game.so'
PIC = [] if WINDOWS else ['-fPIC']
MATH = [] if WINDOWS else ['-lm']
FLAGS = ['-Iinclude','-DALL_SONGS=1','-DAUDIO_MONO=1','-DWS2812=1',
         '-DUSER_AUTOPLAY_CYCLE_TEST=5','-DOLED_SH1106=0','-DTFT_TURBO=0',
         '-DPORT_TEST_TITLE="TUNE"']
