"""The hook modules with a validate_patches, whose sites an instruction patch may not change, for the tools that make
patches.

gen.py calls each module's validate_patches itself and stops on a refused patch. Setup then builds the game without any
code cheat, so tools/cheats.py asks here first and leaves out only the cheat that would be refused.
"""
from types import SimpleNamespace

import dev_warp
import load_menu
import mod_menu
import mod_state
import romfs_mods

MODULES = (load_menu, dev_warp, mod_menu, mod_state, romfs_mods)
BUILD = mod_state.BUILD   # the one build the hooks are for


def refusal(offsets):
    """Why gen.py would refuse patches at these offsets of the 2.0.0 main, or None."""
    table = SimpleNamespace(sites={'main': dict.fromkeys(offsets)})
    for hooks in MODULES:
        try:
            hooks.validate_patches(table)
        except ValueError as e:
            return str(e)
    return None
