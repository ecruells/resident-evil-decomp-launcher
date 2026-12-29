#!/usr/bin/env python3
"""src/shared holds copies of game sources the importers have to agree with bit
for bit: the text codec, the texture hash, the WebP decoder, the Vorbis decoder and
controller.ini. This compares them with the game's repository, or refreshes them.

    python tools/sync_shared.py [--write] [GAME_REPO]

GAME_REPO defaults to ../resident-evil-pc-decomp. Exit code 1 = out of date.
"""
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FILES = ['game/JpnFontTable.h', 'game/LocaleTextCodec.cpp', 'game/LocaleTextCodec.h',
         'game/PrintText.h', 'system/ControllerDefs.h', 'system/HdTextureHash.h', 'third_party/simplewebp.h',
         'third_party/stb_vorbis.c']


def text(path):
    if not os.path.exists(path):
        return None     # new to the list: --write adds it
    with open(path, 'rb') as f:
        return f.read().replace(b'\r\n', b'\n')


def main():
    args = [a for a in sys.argv[1:] if a != '--write']
    game = args[0] if args else os.path.join(os.path.dirname(ROOT), 'resident-evil-pc-decomp')
    stale = [f for f in FILES
             if text(os.path.join(game, 'src', f)) != text(os.path.join(ROOT, 'src', 'shared', f))]
    for f in stale:
        print(('updated ' if '--write' in sys.argv else 'differs ') + f)
        if '--write' in sys.argv:
            with open(os.path.join(ROOT, 'src', 'shared', f), 'wb') as out:
                out.write(text(os.path.join(game, 'src', f)))
    if not stale:
        print('src/shared matches the game')
    return 1 if stale and '--write' not in sys.argv else 0


if __name__ == '__main__':
    sys.exit(main())
