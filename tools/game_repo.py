"""Where the game's repository (resident-evil-pc-decomp) is.

The generators and converters here read the game's source tables and its
assets/ folder, and share its format decoders (pak_view, saturn_room, ...).
It is looked for beside this repository; set RE1_GAME_DIR when it is somewhere
else. Importing this module puts the game's tools/ on sys.path, after this
folder.
"""
import os
import sys

LAUNCHER = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CORE = os.path.join(LAUNCHER, 'src', 'core')
GAME = os.path.abspath(os.environ.get('RE1_GAME_DIR') or os.path.join(
    os.path.dirname(LAUNCHER), 'resident-evil-pc-decomp'))
ASSETS = os.path.join(GAME, 'assets')

if not os.path.isdir(os.path.join(GAME, 'src', 'game')):
    sys.exit('the game repository is not at %s (set RE1_GAME_DIR)' % GAME)
sys.path.append(os.path.join(GAME, 'tools'))
