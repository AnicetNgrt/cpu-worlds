"""Makes the land of a world: every law in nature's order, on this machine, or in pieces on many.
run.py <data> <planet> <level> [--hosts file] [--key file] [--places file] [--until law]
First the whole globe at 7.7 km (level 3), then at <level>. A law whose facts do not hold is skipped (worlds.def).
A law runs again only when its program, its facts or what it reads has changed: sums of all of it are in <level>/laws/<law>.json, with its time and memory.
A field that several laws change is kept once for each of them, <field>@<law>.f32; <field>.f32 points to the newest. So a law that runs again finds the land as it was before it.
A law that is too heavy for <level> runs on wider cells, in <data>/wide-<level>. What it made is laid smoothly over the fine cells; of a field that it changed, only the change."""
import argparse, hashlib, json, os, pathlib, resource, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
from laws import squares

HERE = pathlib.Path(__file__).parent; BUILD = HERE.parent / 'build'; WIDE = 3  # the level of the climate and of all that is counted in months
months = lambda *names: [f'{n}_{m}' for n in names for m in range(1, 13)]
WINDS = months('wind_e', 'wind_n'); MONTHS = months('warmth', 'rain', 'wind_square', 'air_2500', 'air_5000') + WINDS
RIVERS = ['ground', 'water', 'drains_to', 'flow_e', 'flow_n', 'catchment', 'wetness', 'loose', 'grain', 'roundness', 'sorting', 'sediment', 'discharge', 'river_height', 'shift_e', 'shift_n']
YEARLY = ['warmth', 'warmth_swing', 'rain', 'sunlight', 'wind_e', 'wind_n', 'wind_turn', 'frozen_days']
DRIFT = ['drift', 'drift_e', 'drift_n'] + [f'{n}_{k}' for n in ('drift', 'drift_e', 'drift_n') for k in range(1, 5)]

class Law:
    """levels: runs only there. widest: on finer worlds it runs at this level. changes: fields that it takes as they are and changes.
    squares: it runs in squares on many machines, at every level.
    pieces: finer than level 3 it runs in pieces on many machines. Where no piece lies, in the open sea, its fields stay as the coarser level has them."""
    def __init__(self, name, program, when, reads, writes, command, levels=None, widest=99, may_read=(), changes=(), pieces=False, squares=False):
        self.name, self.program, self.when, self.reads, self.writes, self.command, self.levels, self.widest, self.may_read, self.changes, self.pieces, self.squares = name, program, when, reads, writes, command, levels, widest, list(may_read), list(changes), pieces, squares

LAWS = [  # nature's order. {d} data, {p} planet, {l} level, {b} programs
    Law('given', 'given', 'plates', [], ['ground_start', 'free', 'rain', 'thirst', 'runoff', 'storm', 'hardness'], '{b}/given {d} {l} {places}'),
    Law('sea', 'globe', 'plates', ['ground_start'], ['ground', 'water', 'ice'], '{b}/globe sea {d} {p} {l}'),
    Law('impacts', 'cinder', 'scarred', [], ['ground', 'impacts', 'dust_age', 'surface_age', 'rock', 'loose', 'grain', 'sorting', 'roundness'], '{b}/cinder {d} {l}'),
    Law('shell', 'glacia', 'shell', [], ['ground', 'ice'], '{b}/glacia {d} {l}', levels=[WIDE]),
    Law('lava', 'vesper', 'erupts', [], ['ground', 'born', 'cause', 'hardness', 'heat', 'lava_e', 'lava_n', 'melt', 'rock', 'sulphur', 'surface_age'], '{b}/vesper {d} {l}', levels=[WIDE]),
    Law('rivers', 'law_rivers', 'rains', ['ground_start', 'free', 'runoff', 'thirst', 'storm', 'hardness'], RIVERS, '{b}/law_rivers {d} {p} {l} -1 0 0 0', may_read=['buried', 'stack'], changes=['ground', 'water'], pieces=True),
    Law('climate', 'live_climate', 'rains', ['ground', 'water', 'ice'], YEARLY + MONTHS, '{b}/live_climate {d} {l}', levels=[WIDE]),
    Law('ice', 'ice', 'rains', ['ground', 'loose', 'hardness', 'warmth', 'warmth_swing', 'rain'], ['ice', 'ice_flow_e', 'ice_flow_n', 'ice_slide', 'crevasse', 'crevasse_direction', 'ground'], '{b}/ice world {d} {l} 20000', widest=4, changes=['ground']),
    Law('wind', 'wind', 'blows', ['ground', 'water', 'loose', 'warmth', 'sunlight', 'rain', 'discharge', 'ice', 'grain', 'sorting', 'roundness'] + WINDS, ['sand', 'ground', 'loose', 'grain', 'sorting', 'roundness'] + DRIFT, '{b}/wind {d} {p} {l}', widest=4, changes=['ground', 'loose', 'grain', 'sorting', 'roundness']),
    Law('coasts', 'law_coasts', 'rains', ['ground', 'wind_e', 'wind_n', 'wind_turn', 'hardness', 'discharge', 'catchment'], ['wave_height', 'wave_period', 'tide', 'shore', 'wash', 'beach', 'cliff'], '', squares=True),
    Law('plants', 'plants', 'life', ['ground', 'warmth', 'warmth_swing', 'rain', 'sunlight', 'water', 'ice', 'loose', 'catchment'] + months('rain', 'warmth'), ['plant', 'cover', 'plant_height', 'plant_health', 'plant_age', 'soil', 'lichen', 'wetness', 'tree_cover'], '{b}/plants {d} {l}', widest=4, changes=['wetness']),
]

def sha(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        while block := f.read(1 << 22): h.update(block)
    return h.hexdigest()

class World:
    def __init__(self, a):
        self.a = a; self.root = pathlib.Path(a.data) / a.planet; self.root.mkdir(parents=True, exist_ok=True); memory = self.root / 'sums.json'; self.known = json.loads(memory.read_text()) if memory.exists() else {}
        said = subprocess.run([BUILD / 'globe', 'facts', a.planet], check=True, capture_output=True, text=True).stdout; self.facts = {k: v == '1' for k, v in (l.split() for l in said.splitlines())}
        line = next(l for l in (HERE.parent / 'worlds.def').read_text().splitlines() if l.startswith(f'WORLD({a.planet.upper()},')); self.line = hashlib.sha256(line.encode()).hexdigest()

    def file(self, level, field): return self.root / str(level) / f'{field}.f32'
    def finest(self, level, field): return next((l for l in range(level, -1, -1) if self.file(l, field).exists()), None)
    def sum(self, path):
        s = path.stat(); key = f'{s.st_ino} {s.st_size} {s.st_mtime_ns}'
        if key not in self.known: self.known[key] = sha(path)
        return self.known[key]

    def point(self, level, law, fields):
        """Lets each field point to its version of the last law before this one."""
        order = [q.name for q in LAWS]
        for f in fields:
            link = self.file(level, f); link.unlink(missing_ok=True)
            if older := [n for n in order[:order.index(law.name)] if (link.parent / f'{f}@{n}.f32').exists()]: link.symlink_to(f'{f}@{older[-1]}.f32')

    def own(self, level, law):
        """Lets the fields that the law writes point to versions of its own."""
        for f in law.writes:
            link = self.file(level, f); own = link.parent / f'{f}@{law.name}.f32'; own.unlink(missing_ok=True)
            if f in law.changes: subprocess.run(['cp', '--reflink=auto', '--sparse=always', link.resolve(), own], check=True)
            link.unlink(missing_ok=True); link.symlink_to(own.name)

    def commands(self, law, level, reads):
        """What has to run, and the files that are only needed until then."""
        a, d, p = self.a, self.a.data, self.a.planet; globe = [BUILD / 'globe']; words = dict(p=p, b=BUILD, places=a.places)
        folder = self.root / str(level); pieces = folder / f'pieces-{law.name}.txt'; hand_out = [sys.executable, HERE / 'hand_out.py', d, p, level, law.name, pieces, a.hosts] + (['--key', a.key] if a.key else [])
        if (law.squares or (law.pieces and level > WIDE)) and not a.hosts: raise SystemExit(f'{law.name} at level {level} runs in pieces: --hosts is missing')
        if law.squares: pieces.write_text('\n'.join(squares(level)) + '\n'); return [hand_out], []
        if law.pieces and level > WIDE:
            parent = next(l for l in range(level - 1, -1, -1) if (self.root / str(l) / f'drains_to@{law.name}.f32').exists())
            for f in law.writes: self.file(parent, f).unlink(missing_ok=True); self.file(parent, f).symlink_to(f'{f}@{law.name}.f32')  # it goes on from its own land
            return [globe + ['finer', d, p, level, *(f for f in law.writes if f not in law.changes)], [BUILD / 'cut', d, p, parent, level, pieces], hand_out], []
        if level <= law.widest:  # the program reads only its own level
            far = [f for f in reads if self.finest(level, f) != level]
            return ([globe + ['finer', d, p, level, *far]] if far else []) + [law.command.format(d=d, l=level, **words).split()], [self.file(level, f) for f in far]
        at = law.widest; wide = pathlib.Path(d) / f'wide-{level}'; here = wide / p / str(at); here.mkdir(parents=True, exist_ok=True)
        for l in {level} | {self.finest(level, f) for f in reads}:
            if l != at and not (wide / p / str(l)).exists(): (wide / p / str(l)).symlink_to(self.root.resolve() / str(l))
        for f in here.iterdir(): f.unlink()
        fine = [f for f in reads if self.finest(level, f) > at]; far = [f for f in reads if self.finest(level, f) < at]
        for f in reads:
            if self.finest(level, f) == at: (here / f'{f}.f32').symlink_to(self.file(at, f).resolve())
        steps = ([globe + ['coarser', wide, p, level, at, *fine]] if fine else []) + ([globe + ['finer', wide, p, at, *far]] if far else []) + [globe + ['copy', wide, p, at, f, f'{f}_before'] for f in law.changes]
        steps += [law.command.format(d=wide, l=at, **words).split()] + [globe + ['change', wide, p, at, level, f'{f}_before', f, f] for f in law.changes]
        steps += [globe + ['finer', wide, p, level, *(f for f in law.writes if f not in law.changes)]]
        return steps, list({here / f'{f}.f32' for f in reads + law.writes} | {here / f'{f}_before.f32' for f in law.changes})

    def run(self, law, level):
        folder = self.root / str(level); (folder / 'laws').mkdir(parents=True, exist_ok=True); mark = folder / 'laws' / f'{law.name}.json'; self.point(level, law, set(law.reads + law.may_read + law.writes))
        reads = law.reads + [f for f in law.may_read if self.finest(level, f) is not None]
        if lost := [f for f in reads if self.finest(level, f) is None]: print(f'{law.name:9} level {level}: left out, no law has made {", ".join(lost[:6])}{" …" if len(lost) > 6 else ""}', flush=True); return
        with ThreadPoolExecutor(8) as pool: sums = dict(zip(reads, pool.map(lambda f: self.sum(self.file(self.finest(level, f), f)), reads)))
        key = hashlib.sha256(json.dumps([sha(BUILD / law.program), self.line, law.command, min(level, law.widest), sums], sort_keys=True).encode()).hexdigest(); mine = [folder / f'{f}@{law.name}.f32' for f in law.writes]
        if mark.exists() and json.loads(mark.read_text())['key'] == key and all(f.exists() for f in mine):
            for f in law.writes: self.file(level, f).unlink(missing_ok=True); self.file(level, f).symlink_to(f'{f}@{law.name}.f32')
            print(f'{law.name:9} level {level}: as before', flush=True); return
        mark.unlink(missing_ok=True); commands, passing = self.commands(law, level, reads); begun_as = folder / 'laws' / f'{law.name}.begun'
        if (law.pieces or law.squares) and begun_as.exists() and begun_as.read_text() == key:  # stopped half way: the pieces that are done stay
            for f in law.writes: self.file(level, f).unlink(missing_ok=True); self.file(level, f).symlink_to(f'{f}@{law.name}.f32')
            commands = commands[-1:]
        else:
            for f in (folder / 'done').glob(f'{law.name}-*.json'): f.unlink()
            self.own(level, law); begun_as.write_text(key)
        begun = time.time(); before = resource.getrusage(resource.RUSAGE_CHILDREN); parts = []
        with open(folder / 'laws' / f'{law.name}.txt', 'w') as out:
            for c in commands:
                start = time.time()
                if subprocess.run([str(w) for w in c], stdout=out, stderr=subprocess.STDOUT).returncode: raise SystemExit(f'{law.name} failed, see {out.name}')
                parts.append([pathlib.Path(str(c[0])).name, round(time.time() - start)])
        for f in passing: f.unlink(missing_ok=True)
        after = resource.getrusage(resource.RUSAGE_CHILDREN); lost = [f for f, m in zip(law.writes, mine) if not m.exists()]
        if lost: raise SystemExit(f'{law.name} did not write {", ".join(lost)}')
        with ThreadPoolExecutor(8) as pool: made = dict(zip(law.writes, pool.map(self.sum, mine)))
        note = dict(key=key, level=min(level, law.widest), reads=sums, writes=made, seconds=round(time.time() - begun), parts=parts, cpu_seconds=round(after.ru_utime + after.ru_stime - before.ru_utime - before.ru_stime), gigabytes=round(after.ru_maxrss / 1e6, 1), disk_gigabytes=round(sum(m.stat().st_blocks for m in mine) * 512 / 1e9, 1))
        mark.write_text(json.dumps(note, indent=1)); (self.root / 'sums.json').write_text(json.dumps(self.known)); print(f'{law.name:9} level {level}{f" on cells of level {law.widest}" if law.widest < level else ""}: {note["seconds"]} s, {note["cpu_seconds"]} CPU seconds, at most {note["gigabytes"]} GB, {note["disk_gigabytes"]} GB on disk', flush=True)

    def look(self, level):
        """Checks the land and draws it: <level>/check/laws.json, the globe, and three maps of 1,024 cells: the highest place, the mouth of the largest river, and a place taken at random."""
        import numpy as np
        folder = self.root / str(level); out = folder / 'check'; out.mkdir(exist_ok=True); check = HERE.parent / 'check'; n = 256 << level; ground = np.memmap(folder / 'ground.f32', '<f4', 'r'); river = folder / 'discharge.f32'
        said = subprocess.run([BUILD / 'laws', 'world', self.a.planet, self.a.data, str(level)], check=True, capture_output=True, text=True).stdout; (out / 'laws.json').write_text(said); laws = json.loads(said)
        spots = dict(highest=int(ground.argmax()), random=int(np.random.default_rng(level).choice(np.flatnonzero(ground[::97] > 0))) * 97) | (dict(river=int(np.memmap(river, '<f4', 'r').argmax())) if river.exists() else {}); jobs = [[check / 'globe.py', self.a.data, self.a.planet, level, 'ground', out / 'globe.png']]
        for name, i in spots.items(): jobs.append([check / 'map.py', folder, i // (n * n), *(max(0, min(n - 1024, c - 512)) for c in (i % n, i // n % n)), 1024, out / f'{name}.png'])
        with ThreadPoolExecutor(4) as pool: list(pool.map(lambda j: subprocess.run([sys.executable, *map(str, j)], check=True, capture_output=True), jobs))
        bad = [k for k in ('not_a_number', 'river_loops', 'receivers_out_of_range') if laws.get(k)] + (['rivers_to_ends'] if abs(laws.get('rivers_to_ends', 1) / laws.get('rain_to_rivers', 1) - 1) > 0.01 and 'rivers_to_ends' in laws else [])
        print(f'check     level {level}: ' + (f'WRONG: {", ".join(f"{k} {laws[k]}" for k in bad)}' if bad else 'numbers, rivers and water are right') + ('; ' + ', '.join(f'{k} {laws[k]:.3g}' for k in ('wet_share', 'land_draining_to_dry_ends', 'land_flowing_uphill') if k in laws)) + f'; pictures in {out}', flush=True)

    def go(self):
        for level in sorted({min(WIDE, self.a.level), self.a.level}):
            for law in LAWS:
                if self.facts[law.when] and (not law.levels or level in law.levels): self.run(law, level)
                if law.name == self.a.until: break
            self.look(level)

if __name__ == '__main__':
    q = argparse.ArgumentParser(); q.add_argument('data'); q.add_argument('planet'); q.add_argument('level', type=int); [q.add_argument(x) for x in ('--hosts', '--key', '--places', '--until')]
    World(q.parse_args()).go()
