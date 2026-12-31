"""What each law that works on pieces (law_<name>.cpp) reads and writes. goes_on: what it takes from the finest coarser level that it has worked on; a law in squares takes it from the finest level that has it all. squares: its pieces are squares(). alone: no cell of it asks another. steps: a chain of laws. cut: they are the catchments of cut.cpp, and the law writes `piece`, whose land each cell is. (Laws on the whole globe: run.py.)"""
months = lambda *names: [f'{n}_{m}' for n in names for m in range(1, 13)]
WINDS = months('wind_e', 'wind_n'); MONTHS = months('warmth', 'rain', 'wind_square', 'air_2500', 'air_5000') + WINDS
ROCK = ['ground_before_rivers', 'hardness', 'uplift', 'rock', 'old_rock', 'stack', 'buried', 'broken', 'bed_e', 'bed_n', 'bed_thickness', 'crack_direction', 'crack_spacing']
PIECE_LAWS = {
    'bedrock': dict(reads=[], may_read=[], goes_on=[], squares=True, alone=True, writes=ROCK, files=['plates.txt', 'places.txt', '4/old_coast.f32', '4/old_land.f32', '4/old_high.f32']),  # files: laid on every VM once
    'hot_crust': dict(reads=[], may_read=[], goes_on=[], squares=True, alone=True, writes=['ground_before_lava', 'uplift', 'plateau', 'crack_direction']),
    'local_climate': dict(reads=['ground'], may_read=[], goes_on=['ground', 'sunlight'] + MONTHS, squares=True,
                   writes=['warmth', 'warmth_swing', 'rain', 'rain_swing', 'sunlight', 'wind_e', 'wind_n', 'wind_strong_e', 'wind_strong_n', 'wind_turn', 'wind_snow_e', 'wind_snow_n', 'wind_snow_share', 'frozen_days', 'snow_left', 'melt_sun', 'evaporation', 'runs_off', 'sand_dryness']),
    'rivers': dict(reads=['ground_start', 'free', 'runoff', 'thirst', 'storm', 'hardness', 'buried', 'stack', 'rock'], may_read=['frozen_days', 'old_way', 'old_bed'], goes_on=['ground', 'loose', 'shift_e', 'shift_n', 'river_height', 'drains_to', 'discharge', 'catchment', 'sediment'], cut=True,
                   writes=['ground', 'water', 'drains_to', 'flow_e', 'flow_n', 'catchment', 'wetness', 'loose', 'grain', 'roundness', 'sorting', 'sediment', 'discharge', 'river_height', 'shift_e', 'shift_n', 'sulphur', 'piece']),
    'coasts': dict(reads=['ground', 'wind_e', 'wind_n', 'wind_turn'], may_read=['hardness', 'discharge', 'catchment'], goes_on=[], squares=True,
                   writes=['wave_height', 'wave_period', 'tide', 'shore', 'wash', 'beach', 'cliff']),
    'plants': dict(reads=['ground', 'rain', 'warmth'], may_read=['warmth_swing', 'sunlight', 'water', 'wetness', 'shore', 'wash', 'loose', 'grain', 'roundness', 'catchment', 'flow_e', 'flow_n', 'ice'], goes_on=[], squares=True,
                   writes=['plant', 'cover', 'tree_cover', 'plant_height', 'plant_health', 'plant_age', 'soil', 'lichen', 'needle_share', 'shrub_share']),
    'snow': dict(reads=['ground', 'rain', 'warmth', 'warmth_swing', 'wind_e', 'wind_n', 'wind_turn'], may_read=['water', 'ice'], goes_on=[], squares=True, writes=['snow', 'snow_density', 'snow_age']),
}

# Finer than 1.9 km all laws of a piece run one after the other on one VM, and only its tiles come back.
CAUSES = ['warmth', 'warmth_swing', 'rain', 'sunlight', 'wind_e', 'wind_n', 'wind_turn', 'frozen_days', 'evaporation', 'runs_off']  # what fine_climate lays on finer ground
PIECE_LAWS['basin'] = dict(cut=True, steps=['bedrock', 'start', 'fine_climate', 'runoff', 'rivers', 'decay', 'later', 'fine_climate', 'coasts', 'plants', 'snow'],
    files=PIECE_LAWS['bedrock']['files'],
    reads=[], may_read=['live_ground', 'held', 'old_way', 'old_bed'],
    goes_on=['climate_ground=ground@start'] + [f'{f}={f}@rivers' for f in ('ground', 'sorting', 'roundness')] + ['loose=loose@decay', 'grain=grain@decay', 'shift_e', 'shift_n', 'river_height', 'drains_to', 'discharge', 'catchment', 'sediment'] + CAUSES,
    beside=[f'{f}_later={f}' for f in ('ground', 'loose', 'grain', 'sorting', 'roundness')] + ['ice', 'ice_flow_e', 'ice_flow_n', 'crevasse', 'crevasse_direction', 'sand', 'wave_height'],  # and these where they are there
    writes=['ground', 'river_height', 'piece', 'drains_to', 'discharge', 'catchment', 'sediment'])  # only near its edges, for the other pieces

def squares(level, alone=False):
    """Pieces of a law that works where it is, without rivers: windows whose middle halves cover the globe. alone: each cell stands alone, so plain windows side by side."""
    bits = min(12, 8 + level); step = 1 << bits - (not alone); count = max(1, (256 << level) // step); first = 0 if alone else -(step // 2)
    return [f'{i + 1} {face} {x * step + first} {y * step + first} {bits}' for i, (face, y, x) in enumerate((f, y, x) for f in range(6) for y in range(count) for x in range(count))]
