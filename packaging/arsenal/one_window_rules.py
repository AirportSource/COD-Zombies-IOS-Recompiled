"""Use the checkout's One Window wave rules in the Arsenal stage's catalogue.

The stage's challenge.h is generated outside this checkout. Replace its
one_window_waves with the version in src/coop/one_window.h so the Windows
and Android releases run the same rules as the source builds.
"""
from pathlib import Path
import re

SOURCE = Path(__file__).resolve().parents[2] / 'src/coop/one_window.h'
WAVES = re.compile(r'static void one_window_waves\(MapChunk c\)\{\n.*?\n\}\n', re.S)


def apply(text):
    want = WAVES.findall(SOURCE.read_text(encoding='utf-8'))
    have = WAVES.findall(text)
    if len(want) != 1 or len(have) != 1:
        raise ValueError('Unexpected One Window wave rules')
    return text.replace(have[0], want[0])
