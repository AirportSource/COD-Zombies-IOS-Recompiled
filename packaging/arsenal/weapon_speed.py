"""Match the movement speed of the original weapons.

The original game uses one walk and sprint speed for every weapon, including
its SMGs. Eight imported SMG profiles (four base weapons and their upgraded
versions) moved 10% faster. They now use the original speed. Slower profiles,
such as rifles, LMGs and the China Lake, keep their imported values.
"""
import re

FASTER = ('mp5k', 'mpl', 'pm63', 'spectre', 'mp115', 'mpllf', 'tokyo', 'phantom')
ORIGINAL = 1000
ROW = re.compile(r'(\{0x[0-9a-f]{8}u,-?\d+,-?\d+,-?\d+,)(\d+)(,[^}\n]*\}, // )(\w+)')

def moves(text):
    return {m.group(4): int(m.group(2)) for m in ROW.finditer(text)}

def even(text):
    """Return the profile table with the eight fast SMG rows at the original speed."""
    changed = []
    def fix(m):
        if m.group(4) not in FASTER:
            return m.group(0)
        if m.group(2) != '1100':
            raise ValueError('Unexpected movement profile for ' + m.group(4))
        changed.append(m.group(4))
        return m.group(1) + str(ORIGINAL) + m.group(3) + m.group(4)
    result = ROW.sub(fix, text)
    if sorted(changed) != sorted(FASTER):
        raise ValueError('Expected one profile for each fast SMG, found ' + ', '.join(changed))
    faster = [name for name, move in moves(result).items() if move > ORIGINAL]
    if faster:
        raise ValueError('Weapons still faster than the original ones: ' + ', '.join(faster))
    return result
