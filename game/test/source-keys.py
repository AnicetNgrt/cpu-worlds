"""Source changes at the leaves must invalidate persistent observations."""
from pathlib import Path
import runpy
import tempfile

game = Path(__file__).resolve().parents[1]
keys = runpy.run_path(str(game / 'scene' / 'source_keys.py'))
flags = keys['flags']
build = runpy.run_path(str(game / 'build.py'))
assert all(x in build['WORLD'] for x in flags())
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    r = root / 'render'
    r.mkdir()
    (r / 'maps.hpp').write_text('#include "sky.hpp"\n')
    (r / 'watershed.hpp').write_text('# include "flow.hpp"\n')
    (r / 'sky.hpp').write_text('#include "source.hpp"\n')
    (r / 'flow.hpp').write_text('#include "source.hpp"\n')
    (r / 'source.hpp').write_text('0')
    before = flags(root)
    (r / 'other.hpp').write_text('new')
    assert before == flags(root)
    (r / 'source.hpp').write_text('1')
    after = flags(root)
    assert all(a != b for a, b in zip(before, after))
    (r / 'source.hpp').write_text('0')
    assert before == flags(root)
    (r / 'flow.hpp').write_text('#include "other.hpp"\n#include "source.hpp"\n')
    after = flags(root)
    assert before[0] == after[0] and before[1] != after[1]
    (r / 'flow.hpp').write_text('#include "source.hpp"\n')
    assert before == flags(root)
    (r / 'source.hpp').unlink()
    try:
        flags(root)
    except ValueError:
        pass
    else:
        raise AssertionError('missing source reused old revision')
print("Field identities follow source content and transitive additions, removals and edits.")
