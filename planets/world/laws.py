"""What each law that works on pieces (law_<name>.cpp) reads and writes. goes_on: what it takes from the finest coarser level that it has worked on; a law in squares takes it from the finest level that has it all. squares: its pieces are squares(). cut: they are the catchments of cut.cpp, and the law writes `piece`, whose land each cell is. (Laws on the whole globe: run.py.)"""
months = lambda *names: [f'{n}_{m}' for n in names for m in range(1, 13)]
WINDS = months('wind_e', 'wind_n'); MONTHS = months('warmth', 'rain', 'wind_square', 'air_2500', 'air_5000') + WINDS
PIECE_LAWS = {
    'local_climate': dict(reads=['ground'], may_read=[], goes_on=['ground', 'sunlight'] + MONTHS, squares=True,
                   writes=['warmth', 'warmth_swing', 'rain', 'rain_swing', 'sunlight', 'wind_e', 'wind_n', 'wind_strong_e', 'wind_strong_n', 'wind_turn', 'wind_snow_e', 'wind_snow_n', 'wind_snow_share', 'frozen_days', 'snow_left', 'melt_sun', 'evaporation', 'sand_dryness']),
    'rivers': dict(reads=['ground_start', 'free', 'runoff', 'thirst', 'storm', 'hardness', 'buried', 'stack', 'rock'], may_read=['frozen_days'], goes_on=['ground', 'loose', 'shift_e', 'shift_n', 'river_height', 'drains_to', 'discharge', 'catchment', 'sediment'], cut=True,
                   writes=['ground', 'water', 'drains_to', 'flow_e', 'flow_n', 'catchment', 'wetness', 'loose', 'grain', 'roundness', 'sorting', 'sediment', 'discharge', 'river_height', 'shift_e', 'shift_n', 'sulphur', 'piece']),
    'coasts': dict(reads=['ground', 'wind_e', 'wind_n', 'wind_turn'], may_read=['hardness', 'discharge', 'catchment'], goes_on=[], squares=True,
                   writes=['wave_height', 'wave_period', 'tide', 'shore', 'wash', 'beach', 'cliff']),
    'plants': dict(reads=['ground', 'rain', 'warmth'], may_read=['warmth_swing', 'sunlight', 'water', 'wetness', 'shore', 'wash', 'loose', 'grain', 'roundness', 'catchment', 'flow_e', 'flow_n', 'ice'], goes_on=[], squares=True,
                   writes=['plant', 'cover', 'tree_cover', 'plant_height', 'plant_health', 'plant_age', 'soil', 'lichen', 'needle_share', 'shrub_share']),
}

def squares(level):
    """Pieces of a law that works where it is, without rivers: windows whose middle halves cover the globe."""
    bits = min(12, 8 + level); half = 1 << bits - 1; count = max(1, (256 << level) // half)
    return [f'{i + 1} {face} {x * half - half // 2} {y * half - half // 2} {bits}' for i, (face, y, x) in enumerate((f, y, x) for f in range(6) for y in range(count) for x in range(count))]
