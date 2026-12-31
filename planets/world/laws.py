"""What each law that works on pieces (law_<name>.cpp) reads and writes. goes_on: what it takes from the finest coarser level that it has worked on. squares: its pieces are squares() and not catchments. (Laws on the whole globe: run.py.)"""
PIECE_LAWS = {
    'rivers': dict(reads=['ground_start', 'free', 'runoff', 'thirst', 'storm', 'hardness'], may_read=['buried', 'stack'], goes_on=['ground', 'loose', 'shift_e', 'shift_n'],
                   writes=['ground', 'water', 'drains_to', 'flow_e', 'flow_n', 'catchment', 'wetness', 'loose', 'grain', 'roundness', 'sorting', 'sediment', 'discharge', 'river_height', 'shift_e', 'shift_n']),
    'coasts': dict(reads=['ground', 'wind_e', 'wind_n', 'wind_turn'], may_read=['hardness', 'discharge', 'catchment'], goes_on=[], squares=True,
                   writes=['wave_height', 'wave_period', 'tide', 'shore', 'wash', 'beach', 'cliff']),
}

def squares(level, bits=12):
    """Pieces of a law that works where it is, without rivers: windows whose middle halves cover the globe."""
    half = 1 << bits - 1; count = max(1, (256 << level) // half)
    return [f'{i + 1} {face} {x * half - half // 2} {y * half - half // 2} {bits}' for i, (face, y, x) in enumerate((f, y, x) for f in range(6) for y in range(count) for x in range(count))]
