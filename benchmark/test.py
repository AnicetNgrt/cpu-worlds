#!/usr/bin/env python3
"""benchmark/test.py   tries the rules of the keeper and of the queue, without a VM. It takes seconds and ends with an error if one does not hold."""
import ast, collections, hashlib, importlib.util, inspect, json, os, re, shutil, subprocess, sys, tempfile, time

HERE = os.path.dirname(os.path.abspath(__file__))
os.environ['CPUW_BENCH'] = HOME = tempfile.mkdtemp()
sys.dont_write_bytecode = True


def sha(name):
    return hashlib.sha256(name.encode()).hexdigest()


# The keeper: which language is built for which version, and when it joins the round. The round is on r, players have r.
with open(f'{HERE}/run') as f:
    run = {'__name__': 'run', '__file__': f'{HERE}/run'}
    exec(compile(f.read().split("if sys.argv[1:] != ['keep']")[0], 'run', 'exec'), run)
LANGUAGES, MINE = ('blood', 'odin'), 'own1'  # MINE: the newest commit of each language's own code
order = {'r': 1, 'a': 2, 'b': 3}  # versions, the oldest first


SAME = {'other': 'a'}  # a version whose drawing code is that of another


def turn(what, does, joins, checks=(), asks='', built=None, building=None, open_=0, broken=(), rests=(), wrong='', flies=LANGUAGES, live='r', on='r'):
    """One turn of Releases. checks: [version, passed], the newest first."""
    did, joined = [], []
    checks = [{'commit': v, 'code': v, 'passed': passed, 'trial': False, 'against': 'r', 'pictures': None, 'flown': 0, 'of': 250, 'died': [], 'once': [], 'notes': None, 'cost': None, 'asked': 1, 'answered': time.time() if passed is not None else None, 'program': v} for v, passed in checks]
    state = {'round': {'commit': on, 'code': on, 'program': 'cpp', 'ports': {l: MINE for l in flies}}, 'programs': {'cpp': 'cpp', **{l: 'old' for l in flies}}, 'waiting': open_, 'running': 0, 'broken': list(broken), 'rests': list(rests)}

    def line(private, do, *rest, **said):
        if do == 'want':
            joined.append(next(l for l in said['programs'] if l != 'cpp'))
        elif do == 'rest':
            did.append(f'{rest[0]} rests')
        return checks if do == 'checks' else state
    run.update(line=line, settings=lambda: {'BUILDER_VM': 'b', 'BENCH_CHECK_VM': 'c', 'BENCH_VM': 'q', 'BENCH_BROKEN': wrong, **{f'BENCH_BUILD_VM_{l.upper()}': l for l in LANGUAGES}},
               boat=lambda *a, **k: f'{{"version":"{live}","since":"2000"}}\n\n{asks}' if 'turns-link' in a[-1] else '', code=lambda c: SAME.get(c, c), port=lambda l: MINE, maps=lambda *a: [], stop=lambda vm, l, *a: did.append(f'stop {l}'),
               git=lambda *a, **k: ''.join(f'ports/{l}/build.sh\n' for l in LANGUAGES) if a[0] == 'ls-files' else str(order.get(a[-1], 1)) if '--format=%ct' in a else 'x', print=lambda *a, **k: None, BUILT='')
    keeper = run['Releases']()
    keeper.main, keeper.answer, keeper.tell, keeper.ours, keeper.building = lambda p: None, lambda *a: None, lambda *a: None, lambda c: True, dict(building or {})
    keeper.built = {f'{l} r': [MINE, 'old'] for l in LANGUAGES} if built is None else built
    keeper.begin = lambda name, do, *a: did.append(' '.join([name, *(x for x in a[1:3] if isinstance(x, str) and x not in name.split())])) or True
    keeper.turn()
    assert (sorted(did), sorted(joined)) == (sorted(does), sorted(joins)), f'{what}: it does {did} and {joined} join, but should do {does} and {joins} join'


old = {'blood r': [MINE, 'old'], 'odin r': [MINE, 'old']}
new = {**old, 'odin r': ['own0', 'new']}  # built from another commit, and not the newest
turn('all is done', [], [])
turn('a new program waits for the end of the round', ['odin r'], [], built=new, open_=9000)
turn('it joins when few runs are left', ['odin r'], ['odin'], built=new, open_=200)
turn('those that are ready join together', ['blood r', 'odin r'], ['blood', 'odin'], built={**new, 'blood r': ['own0', 'new']})
turn('it joins at once if the one that flies draws most flights wrong', ['odin r'], ['odin'], built=new, open_=9000, broken=['odin'])
turn('it joins at once if its bytes are the same', ['odin r'], ['odin'], built={**old, 'odin r': ['own0', 'old']}, open_=9000)
turn('a language that is wrong rests', ['odin rests'], [], wrong=f'odin={MINE}')
turn('its next program joins at once', [], ['odin'], built={**old, 'odin r': ['own2', 'new']}, wrong=f'odin={MINE}', rests=['odin'], open_=9000)
turn('a round has just begun: what is built joins, also from an older commit, and the newest is built', ['odin r'], ['blood', 'odin'], built=new, flies=(), open_=9000)
turn('players have a version whose drawing code another one was checked with: the round goes to that one', ['round a a'], [], checks=[('a', True), ('r', True)], live='other')
turn('and stays there', [], [], checks=[('a', True), ('r', True)], live='other', on='a', built={f'{l} a': [MINE, 'old'] for l in LANGUAGES})
turn('no language is built for a version that is being checked', ['sheets a r'], [], checks=[('a', None), ('r', True)], asks='1 a.ask\n')
turn('the versions that passed come next, the first of them first', ['blood a', 'odin a'], [], checks=[('b', True), ('a', True), ('r', True)])
turn('then the last one', ['blood b', 'odin b'], [], checks=[('b', True), ('a', True), ('r', True)], built={**old, 'blood a': [MINE, 'x'], 'odin a': [MINE, 'x']})
turn('a new program is built first for what players have', ['blood a', 'odin r'], [], checks=[('a', True), ('r', True)], built=new, open_=9000)
turn('and that ends a build for a later version', ['blood a', 'stop odin'], [], checks=[('a', True), ('r', True)], built=new, building={'odin': 'a'}, open_=9000)
turn('a round that has just begun does not wait for the build of another version', ['stop blood', 'odin r'], [], checks=[('a', True), ('r', True)], built={}, building={'blood': 'a'}, flies=())
turn('a build for a version that nobody will have ends', ['stop blood', 'odin a'], [], checks=[('a', True), ('r', True)], building={'blood': 'b'})

# The keeper does not pay for many VMs that bring little
fleet, flies, dry = run['Keeper'](), {'brought': 60, 'vms': 390, 'waiting': 9, 'running': 9}, {'brought': 13, 'vms': 367, 'waiting': 9, 'running': 9}  # as on 31 December at 08:40
assert (fleet.fewer(flies, 400), fleet.fewer(dry, 400)) == (400, 400), 'a pause is normal'
fleet.fed -= run['DRY'] + 1
assert fleet.fewer(dry, 400) == run['FEW'], 'few VMs are kept when few results come'
assert (fleet.fewer({**dry, 'brought': 2, 'vms': 20}, 400), fleet.fewer(dry, 400)) == (400, 400), 'all come back when the few bring what is normal'

new_, full = {'hydrated': False}, {'hydrated': True}
assert [run['room'](v) for v in ([], [full] * 400, [full] * 90 + [new_] * 30, [new_] * 300)] == [40, 40, 10, 0], 'the fleet grows only as fast as new VMs get their files'

# The queue, with two flights that need no town
spec = importlib.util.spec_from_file_location('line', f'{HERE}/line.py')
line = importlib.util.module_from_spec(spec)
spec.loader.exec_module(line)
for folder, names in (('flights', 'fg'), ('views', '1234')):
    os.makedirs(f'{HOME}/{folder}')
    for n in names:
        with open(f'{HOME}/{folder}/{"views-" * (folder == "views")}{n}', 'wb') as f:
            f.write(sha(n).encode() * 460)
open(f'{HOME}/towns', 'w').close()
db, queue = line.database(), line.Queue.__new__(line.Queue)
queue.broken = lambda *a: None


def delayed_request():
    # A worker can sit behind a film upload longer than SILENT. Make
    # time advance only when we acquire the lock, without sleeping.
    import io
    clock = [1000.]
    client = line.Queue.__new__(line.Queue)
    client.path = '/next'
    client.headers = {'Content-Length': '2'}
    client.rfile = io.BytesIO(b'{}')

    def delayed_lock(op, asked):
        clock[0] += line.SILENT + 1
        return op(db)

    client.alone_with = delayed_lock
    client.hear = lambda db, say, video, size, now: now
    got = []
    client.answer = got.append
    original = line.time.time
    try:
        line.time.time = lambda: clock[0]
        client.do_POST()
        assert got == clock, 'give the VM a full lease at dispatch'
    finally:
        line.time.time = original


delayed_request()
db.execute("savepoint crash_priority")
for lang, how, code in [('cpp', 'failed', -11), ('check', 'died', -11), ('cpp', 'failed', -1),
                        ('check', 'stolen', -11), ('odin', 'failed', -11)]:
    db.execute('insert into unused(flight,language,how,numbers) values(?,?,?,?)',
               (lang, lang, how, line.json.dumps({'error': f'the player ended with {code} during setup'})))
crashes = """select flight from unused where language in ('cpp', 'check') and how in ('failed', 'died')
             and json_extract(numbers, '$.error') like 'the player ended with -11%'"""
assert sorted(x[0] for x in db.execute(crashes.replace('from unused', 'from unused indexed by unused_core_crashes'))) == ['check', 'cpp']
db.execute("rollback to crash_priority")
db.execute("release crash_priority")


def check(version, trial=False):
    line.check({'commit': version, 'committed': 1, 'code': version, 'program': sha(version), 'asked': time.time(), 'maps': [], 'against': 'none', 'trial': trial})


def fly(vm, answer=lambda flight: {'marks': ['1'], 'pictures': 30}, holds=(), over=True):
    """This VM takes a run of a check and answers. Gives the version and the flight."""
    now, runs = time.time(), queue.pick(db, {sha(v): [] for v in holds}, vm, True, None)
    if not runs:
        return None
    r = runs[0]
    db.execute("update run set state='running', vm=?, heard=? where flight=? and language=? and n=?", (vm, now, r['flight'], r['language'], r['n']))
    db.execute('insert or ignore into vm(name, first, heard) values(?,?,?)', (vm, now, now))
    db.execute('insert into handed(job, at, flight, language, n, vm) values(?,?,?,?,?,?)', (f'{vm}-{now}', now, r['flight'], r['language'], r['n'], vm))
    if over:
        queue.take(db, {k: r[k] for k in ('flight', 'language', 'n', 'key', 'program', 'track')}, f'{vm}-{now}', {'noise': 0, **answer(r['flight'])}, 1, vm, b'', '', now)
    return db.execute('select name from version where id=?', (r['n'],)).fetchone()['name'], r['flight']


def found(version):
    return next(c for c in line.checks(db) if c['commit'] == version)


assert line.state(db)['brought'] == 0, 'the keeper reads this'
check('t', trial=True), check('a'), check('b')
before = [tuple(r) for r in db.execute("select flight, n, state from run where language='check' order by 1, 2")]
check('b')
assert before == [tuple(r) for r in db.execute("select flight, n, state from run where language='check' order by 1, 2")], 'a check that is asked for twice stands once'
try:
    line.check({'commit': 'b', 'committed': 1, 'code': 'b', 'program': sha('other'), 'asked': 1, 'maps': [], 'against': 'none', 'trial': False})
    raise AssertionError('a check with another program of the same version is refused')
except SystemExit as no:
    assert 'checked already' in str(no)
# A checked program records its own reference frames. A failure in the
# concurrent language round can only cancel its dependent timings.
db.execute("savepoint unrelated")
db.execute("insert into run(flight,language,n,tries) values('f','cpp',0,2)")
db.execute("insert into run(flight,language,n) values('f','other',0)")
line.again(db, ('f', 'cpp', 0), 'its VM went silent')
assert db.execute("select count(*) from run where flight='f' and state='failed' and language!='check'").fetchone()[0] == 2
assert db.execute("select count(*) from run where flight='f' and state='waiting' and language='check'").fetchone()[0] == 3
assert found('a')['flown'] == 0
db.execute("rollback to unrelated")
db.execute("release unrelated")
assert collections.Counter(fly(f'vm{i}', over=False)[0] for i in range(6)) == {'a': 3, 'b': 3}, 'two checks share the VMs evenly'
assert fly('holds', holds=['b'], over=False)[0] == 'b', 'a VM stays with the version whose program it holds'
assert [fly(f'more{i}', over=False)[0] for i in range(5)].count('t') == 0 and fly('last', over=False)[0] == 't', 'a trial comes last'
db.execute("update run set state='done'")
# A flight that takes long goes to a second VM on another host, also to one that has not flown in this check. Whoever is first counts, and the other is stopped
check('s')
id = db.execute("select id from version where name='s'").fetchone()['id']
for name, host in (('s0', 'A'), *((f's{i}', 'B') for i in range(1, 6)), ('same', 'A'), ('other', 'C'), ('third', 'D')):
    db.execute("insert or replace into vm(name, first, heard, host, result) values(?,?,?,?,1)", (name, time.time(), time.time(), host))
assert all(fly(f's{i}', over=i > 0) for i in range(6)) and not line.overdue(db, id)
assert fly('other', over=False) is None, 'not before its time, also when nothing else waits'
db.execute("update handed set at=at - 1 - ? where vm='s0'", (line.LONG,))
late = line.overdue(db, id)
assert len(late) == 1 and fly('same', over=False) is None and fly('s0', over=False) is None, 'its host may be what is slow'
still = lambda vm: bool(queue.mine(db, {k: late[0][k] for k in ('flight', 'language', 'n', 'key')}, vm))
assert fly('other', over=False) == ('s', late[0]['flight']) and fly('third', over=False) is None and still('s0') and still('other'), 'one at a time'
db.execute("update handed set at=at - 1 - ? where vm='other'", (line.LONG,))
had, line.EXTRA = line.EXTRA, 1
assert fly('third', over=False) is None, 'a version that hangs everywhere does not get all VMs'
line.EXTRA = had
assert fly('third') == ('s', late[0]['flight']) and not still('s0') and not still('other') and not line.overdue(db, id), 'the others are stopped'
db.execute("update run set state='done' where language='check'")
for name in ('s0', 's1', 's2', 's3', 's4', 's5', 'same', 'other', 'third'):
    db.execute('delete from vm where name=?', (name,)), db.execute('delete from handed where vm=?', (name,))

# Many VMs share the same towns while those who were first still get ready, and few when they fly already
with open(f'{HOME}/towns', 'w') as f:
    f.write('slow 0 0 0 0 0 1200\n')
check('m')
db.execute("update run set towns='slow' where language='check' and n=(select max(id) from version)")
assert [fly(f'm{i}', over=False) is not None for i in range(5)] == [True] * 5, 'who comes at once helps'
assert db.execute("select count(*) from run where language='check' and state='waiting'").fetchone()[0] == 1
db.execute("update handed set at=at - 140 where vm like 'm%'")
assert fly('m9', over=False) is None, 'who comes late would be ready when the others are done'
db.execute("update run set state='done', towns='' where language='check'")
# A flight with many towns does not wait for the VM that flies another one with the same towns: getting them ready takes longer than all else
many = ','.join(f'town{i}' for i in range(29))
with open(f'{HOME}/towns', 'w') as f:
    f.writelines(f'town{i} 0 0 0 0 0 40\n' for i in range(29))
check('w')
w = "language='check' and n=(select max(id) from version)"
db.execute(f"update run set towns=? where {w} and flight in (select flight from run where {w} order by flight limit 2)", (many,))
db.executemany("insert into result(at, flight, language, n, vm, numbers) values(?, 'x', 'odin', 0, ?, ?)", [(time.time(), f'w{i}', '{"noise": 0.0}') for i in range(3)])
took = [db.execute(f"select towns from run where {w} and flight=?", (fly(f'w{i}', over=False)[1],)).fetchone()['towns'] for i in range(3)]
assert took.count(many) == 2, 'both go out at once'
db.execute("update run set state='done', towns='' where language='check'")
open(f'{HOME}/towns', 'w').close()
check('c')
assert len([fly(f'c{i}') for i in range(6)]) == 6 and (found('c')['flown'], found('c')['of'], found('c')['passed']) == (6, 6, True), 'the views count in a check'
line.check({'commit': 'same', 'committed': 1, 'code': 'same', 'program': sha('c'), 'asked': time.time(), 'maps': [], 'against': 'none', 'trial': False})
assert {r[0] for r in db.execute("select state from run where language='check' and n=(select id from version where name='same') and flight like 'views%'")} == {'done'}, 'the very same program does not draw them again'
db.execute("update run set state='done' where language='check'")
check('d')
while found('d')['passed'] is None:
    assert fly(f'd{time.time()}', lambda flight: {'error': 'a view without numbers was drawn'} if flight == 'views-3' else {'marks': ['1'], 'pictures': 30}), 'somebody flies what is left'
assert found('d')['passed'] is False and [d['flight'] for d in found('d')['died']] == ['views-3'], 'a view that must be refused and is drawn makes the answer no'

# A VM whose first two jobs fail goes, and says nothing about the version, unless many say the same
check('e')
for vm in ('ill', 'ill2'):
    assert [fly(vm, lambda flight: {'error': 'the player ended with 1: no map'})[0] for _ in range(2)] == ['e', 'e']
    assert db.execute('select back from vm where name=?', (vm,)).fetchone()['back'] == 2, 'it gets no more work'
assert found('e')['passed'] is None and not found('e')['died'], 'two VMs that never did a run well do not refuse a version'
while found('e')['passed'] is None:
    assert fly(f'e{time.time()}'), 'the flights that failed there are flown by others'
assert found('e')['passed'], 'and it passes'
check('h')
while found('h')['passed'] is None:
    assert fly(f'h{time.time()}', lambda flight: {'error': 'the player ended with -11: '})
assert found('h')['passed'] is False, 'a version that crashes everywhere is refused, also by new VMs'
assert not line.checking(db) and found('h')['of'] == 6, 'the flights that are left do not count as waiting'
check('k'), fly('k0'), fly('k1')
while found('k')['passed'] is None:
    assert [fly(vm, lambda flight: {'error': 'the player ended with 1: '}) for vm in ('k0', 'k1')] != [None, None], 'VMs that did a run well are believed'
assert found('k')['passed'] is False
db.execute("insert into run(flight, language, n, tries, state, key) values('z', 'cpp', 0, 2, 'failed', 'x'), ('z', 'odin', 0, 0, 'failed', 'x')")
db.execute("update run set why='there are no right pictures to compare with: it crashed' where flight='z' and language='odin'")
db.execute("insert into vm(name, first, heard) values('ill3', 1, 1)")
db.executemany("insert into handed(job, at, flight, language, n, vm, ended, how) values(?, 1, 'z', 'cpp', 0, 'ill3', 1, 'failed')", [('1',), ('2',)])
queue.never(db, 'ill3', 1)
assert [tuple(r) for r in db.execute("select state, tries from run where flight='z' order by language")] == [('waiting', 0), ('waiting', 0)], 'its runs wait again, and that was no try'
db.execute("delete from run where flight='z'")

# VMs give files to each other, and the queue's VM only what nobody else can give
os.makedirs(f'{HOME}/programs', exist_ok=True)
open(f'{HOME}/programs/file', 'w').close()
line.Queue.here = 'queue'


def asks(vm, **more):
    return queue.giver({'vm': vm, 'address': vm, 'name': 'file', **more}, time.time())


assert [asks(v) for v in 'abc'] == [{'from': 'queue'}] * 2 + [{'wait': 1}] and asks('a', got=True) == {}
assert [asks(v) for v in 'cdef'] == [{'from': 'a'}] * 2 + [{'from': 'queue'}, {'wait': 1}], 'two take it from a VM at once, then the queue helps'
assert asks('c', bad='a') == {'wait': 1} and asks('b', got=True) == {} and asks('c') == {'from': 'b'}, 'a VM that is gone is asked no more'
line.Queue.words['c'] = time.time() - 31
assert asks('g') == {'from': 'b'} and asks('h') == {'from': 'b'} and asks('i') == {'from': 'queue'}, 'a VM that was deleted while it took a file holds no place'

# What a check says of the cost: which flights got dearer, each from its own two runs
kept, was = (line.spent, line.tools), line.sqlite3.connect(':memory:')
was.row_factory = line.sqlite3.Row
was.execute('create table version(id, name, trial, against)')
was.executemany('insert into version values(?,?,0,?)', [(1, 'old', None), (2, 'new', 'old')])
line.tools, line.spent = lambda **k: {'round': {'commit': 'old'}}, lambda db, id, what: {(f'f{i}', ''): 100 + (id == 2) * i for i in range(line.FEW + 20)}
was.execute('create table result(flight, language, n)')
was.executemany("insert into result values(?, 'check', 2)", [('f1',), ('dark',), ('dark~1',), ('views-1',)])
said = line.cost(was, was.execute('select * from version where id=2').fetchone())
last = line.FEW + 19
assert list(said['dearest'])[:2] == [f'f{last}', f'f{last - 1}'] and len(said['dearest']) == 10 and said['dearest'][f'f{last}'] == round(1 + last / 100, 3) and said['dearer'] == last - 5 and said['uncounted'] == ['dark'], said
line.spent, line.tools = kept

# Which VMs go back: name, share of its cores, host
now = time.time()
line.tools(wanted=20)


def place(vms, first=now - 5000):
    db.execute('delete from vm')
    db.executemany('insert into vm(name, first, heard, cores, tested, host, result) values(?,?,?,?,?,?,?)', [(name, first, now, cores, now, host, now) for name, cores, host in vms])
    return sorted(name for name, *_ in vms if queue.poor(db, db.execute('select * from vm where name=?', (name,)).fetchone(), now))


good = [(f'g{i}', 0.99, f'h{i}') for i in range(20)]
assert place([*good, ('bad', 0.7, 'x'), ('so', 0.85, 'y')]) == ['bad', 'so'], 'VMs with too few cores go back'
assert place([*good[:16], *((f'b{i}', 0.5 + i / 100, 'x') for i in range(4))]) == ['b0'], 'the worst go first, and enough stay'
assert place([*good[:12], ('bad', 0.5, 'x')]) == [], 'nobody goes while too few work'
assert place([*good[:4], *((f'n{i}', 0.85, f'n{i}') for i in range(20)), ('bad', 0.7, 'x')], first=now - 60) == ['bad'], 'the limit is lower while good places are short'
assert place([*good[:4], *((f'n{i}', 0.7 + i / 1000, f'n{i}') for i in range(20))], first=now - 60) == [], 'nobody goes while there is nothing better'
db.executemany('insert into unused(at, flight, language, n, vm, how) values(?,?,?,?,?,?)', [(now - 9000, 'f', 'cpp', 0, 'old', 'stolen')] * 3)
assert place([*good, ('old', 0.93, 'x'), ('here', 0.94, 'x'), ('better', 0.96, 'x'), ('other', 0.93, 'y')]) == ['here', 'old'], 'nobody stays on a host that took many runs today, unless it is good now'
place([*good[:17], ('bad', 0.5, 'x')])
db.executemany('insert into vm(name, first, heard, cores, tested, host) values(?,?,?,?,?,?)', [(name, now - 60, now, cores, now, name) for name, cores in (('new', 0.6), ('new2', 0.99), ('new3', 0.99))])
assert [queue.poor(db, db.execute('select * from vm where name=?', (n,)).fetchone(), now) for n in ('bad', 'new', 'new2')] == [False, True, False], 'who flies waits until new VMs have flown, a new one goes at once'
db.execute("delete from vm where name='bad'"), db.execute("update vm set cores=0.4 where name like 'g%'")
assert queue.poor(db, db.execute("select * from vm where name='new'").fetchone(), now), 'a new one goes also when many of those at work have it worse'
db.execute("update vm set cpu=iif(name='new2', 'AMD EPYC family 25 model 160 stepping 2 x16', 'AMD EPYC family 26 model 2 stepping 1 x16')")
goes_back = lambda name: queue.poor(db, db.execute('select * from vm where name=?', (name,)).fetchone(), now)
assert goes_back('new2') and not goes_back('new3'), 'a new one with an older processor goes back'
line.tools(wanted=99)
assert not goes_back('new2'), 'but not while too few are there'
line.tools(wanted=20)
db.execute("update vm set result=? where name='new2'", (now,))
assert not goes_back('new2'), 'but not one that has flown'
db.execute("update vm set result=null where name='new2'"), db.execute("update vm set cpu=(select cpu from vm where name='new2') where name like 'new%'")
assert not goes_back('new2'), 'and none while Boat has nothing better'

for where in ("result where job='x'", "handed where job='x'", "unused where vm='x' and how='stolen' and at > 0", "result where flight='f' and language='cpp' and key='k'", "handed where vm='x' and at > 0"):
    plan = ' '.join(r['detail'] for r in db.execute(f'explain query plan select * from {where}'))
    assert 'SCAN' not in plan, f'each request asks for this, and the tables grow without end: {where}'

# A queue that is behind drops the requests that no VM waits for any more, and takes no VM for silent meanwhile
line.Queue.db = db
for waited, runs, behind in (1, True, False), (15, True, True), (40, False, True):
    line.Queue.since, did = 0, []
    try:
        queue.alone_with(did.append, time.time() - waited)
    except TimeoutError:
        pass
    assert (bool(did), line.Queue.since > 0) == (runs, behind), f'a request that waited {waited} s'
db.execute('delete from run'), db.execute("insert into run(flight, language, n, state, vm) values('f', 'cpp', 0, 'running', 'x')"), db.execute("insert into run(flight, language, n) values('f', 'odin', 0)")
for _ in range(20):
    db.execute("update run set state='running', vm='gone' where language='cpp'"), db.execute('delete from vm'), db.execute('delete from handed')
    now = time.time()
    db.execute("insert into vm(name, first, heard) values('gone', ?, ?)", (now - 900, now - 100))
    db.execute("insert into handed(job, at, flight, language, n, vm) values('j', ?, 'f', 'cpp', 0, 'gone')", (now - 200,))
    queue.path, line.Queue.since, line.Queue.last = '/next', now - 900, now
    queue.hear(db, {'vm': 'here', 'code': 'another'}, b'', 0, now)
assert [r['state'] for r in db.execute('select state from run')] == ['waiting'] * 2, 'a run whose VM went silent waits again, however often'

# A worker throws away answers that it does not know, and tries again until it gives up
with open(f'{HERE}/worker.py') as f:
    knows = ast.literal_eval(re.search(r'^SAYS = ({.*?})', f.read(), re.M)[1])
says = set(re.findall(r"return {'(\w+)'", inspect.getsource(line.Queue.hear)))
assert {'test', 'wait', 'renew', 'go'} <= says <= knows, f'the queue says {says - knows}, which no worker understands'

# New code goes to a few VMs first
db.execute('delete from vm'), db.execute('delete from result'), db.execute('delete from unused'), db.execute("update run set state='done'")
db.execute("insert or replace into run(flight, language, n, state) values('f', 'cpp', 0, 'waiting')")
db.executemany('insert into vm(name, first, heard, cores, tested, host, result) values(?,?,?,?,?,?,?)', [(f'o{i}', now - 5000, now, 0.99, now, f'h{i}', now) for i in range(20)])
queue.path = '/next'


def begin(code='new', ago=0):
    db.execute('delete from tried')
    line.tools(next={'code': code, 'at': time.time() - ago, 'passed': None, 'why': ''})


def goes(*vms):
    return [vm for vm in vms if queue.tries(db, line.tools()['next'], {'vm': vm}, time.time())]


def brings(vm, how='ok'):
    if how == 'ok':
        db.execute("insert into result(at, vm, flight, language, n) values(?,?,'f','cpp',?)", (time.time() + 1, vm, db.execute('select count(*) from result').fetchone()[0]))
    else:
        db.execute("insert into unused(at, vm, flight, language, n, how) values(?,?,'f','cpp',0,?)", (time.time() + 1, vm, how))
    return line.tried(db)['next']['passed']


olds, news = [f'o{i}' for i in range(20)], [f'fresh{i}' for i in range(20)]
begin()
assert goes(*olds) == [] and goes(*news) == news[:line.BEGIN], 'new VMs try it first, but only a few: they take long'
line.tools(next={**line.tools()['next'], 'at': time.time() - line.NEWS - 1})
assert goes(*olds) == olds[:line.TRY - line.BEGIN], 'the other places are for those at work'
begin(ago=line.NEWS + 1)
assert goes(*olds) == olds[:line.TRY - 1] == goes(*olds) and goes(*news) == news[:1], 'then others too, but only a few, these stay with it, and one place is kept for a new one'
assert [brings(vm) for vm in [*olds[:4], *olds[:4]]] == [None] * 8, 'it is not known to work before a new VM flew with it'
begin(ago=line.NEWS + 1)
db.execute('delete from result')
assert goes('fresh0', *olds) == ['fresh0', *olds[:4]] and [brings(vm) for vm in ('fresh0', *olds[:4])] == [None] * 4 + [True], 'good runs of enough VMs let it go to all'
assert goes('fresh9') == [] and goes('fresh0') == ['fresh0'], 'nobody else is taken meanwhile'
begin(ago=line.TRIED + 1)
goes(*news[:5])
assert brings('fresh0') is False and goes(*news[:5]) == [], 'without enough good runs in time the old one stays, also for those that tried'
begin(ago=line.NEWS + 1)
db.execute('delete from result')
goes('fresh0', *olds)
assert [brings(vm, 'failed') for vm in olds[:4]] and [brings(vm) for vm in ('fresh0', *olds[:4])] == [None] * 5, 'one that fails often does not pass'
begin(ago=line.NEWS + 1)
for i in range(9):
    goes(*(f'dies{i}-{j}' for j in range(9)))
    db.execute("update vm set heard=0 where name like 'dies%'")
assert db.execute('select count(*) from tried').fetchone()[0] <= 4 * line.TRY, 'one that ends its VMs gets no more of them'
begin(ago=line.NEWS + 1)
db.execute("insert or replace into run(flight, language, n, state) values('f', 'check', 9, 'running')")
assert goes(*olds) == olds[:line.TRY - 1] and line.tried(db)['next']['at'] < time.time() - 9, 'it is tried also while a check flies'
assert line.tried(db)['checks'], 'but the keeper sees the check, and waits with the others'
db.execute('update result set took=60')
line.NEXT, seen = True, queue.of_check
queue.of_check = lambda *a: 1 / 0
assert all(r['language'] != 'check' for r in queue.pick(db, {}, 'o0', True, None) or []), 'and the next queue gives out no flight of it'
line.NEXT, queue.of_check = False, seen
db.execute("update run set state='waiting' where language='check'")
db.execute("update vm set heard=?, result=iif(name like 'o%', 1, null)", (time.time(),))
assert [bool(queue.of_check(db, held, vm, {'id': 9, 'program': 'p', 'name': 'v'})) for held, vm in (({}, 'fresh0'), ({'x': ''}, 'fresh0'), ({}, 'o0'))] == [False, True, True], 'no flight of a check for a VM that still fetches its files'
of = {'id': 9, 'program': 'p', 'name': 'v'}
db.execute("insert or replace into version(id, name, asked, began) values(9, 'v', 1, ?)", (time.time(),))
db.execute("insert into result(at, flight, language, n, vm, numbers) values(?, 'f', 'cpp', 0, 'o1', '{\"instructions\": 0}')", (time.time() + 999,))  # its last one
assert [bool(queue.of_check(db, {}, vm, of)) for vm in ('o0', 'o1')] == [True, False], 'a VM that counts no instructions takes no flight of a check'
db.execute("update vm set cpu=iif(name='o2', 'AMD EPYC family 25 model 160 stepping 2 x16', 'AMD EPYC family 26 model 2 stepping 1 x16') where name in ('o2', 'o3')")
assert [bool(queue.of_check(db, {}, vm, of)) for vm in ('o2', 'o3')] == [False, True], 'nor one with a slow processor'
loses = lambda vm, noise: db.execute("insert into result(at, flight, language, n, vm, numbers) values(?, 'f', 'odin', 0, ?, ?)", (time.time(), vm, json.dumps({'noise': noise})))
loses('o3', 0.07)
assert queue.of_check(db, {}, 'o3', of), 'a host may take a little'
loses('o3', 0.09)
assert not queue.of_check(db, {}, 'o3', of), 'a VM on a busy host leaves the last flights to others'
db.execute('update version set began=began - 21 where id=9')
db.execute("update handed set at=at - 21 where language='check'")
assert queue.of_check(db, {}, 'o1', of) and queue.of_check(db, {}, 'o2', of) and queue.of_check(db, {}, 'o3', of), 'unless nobody else has come for 20 seconds'
db.execute('savepoint towns')
large, larger = (','.join(f't{i}' for i in range(n)) for n in (22, 30))
db.execute("update run set state='waiting', towns='' where language='check' and n=9")
db.executemany("insert into run(flight, language, n, state, towns, program) values(?, 'check', 9, 'waiting', ?, 'p')", [('large', large), ('larger', larger), *((f'light{i}', '') for i in range(line.FINAL))])
db.execute('update version set began=? where id=9', (time.time(),))
first = lambda vm: (queue.of_check(db, {}, vm, of) or {'towns': None})['towns']
assert first('o3') == '', 'a VM on a busy host flies while many flights are left, but not those with many towns'
db.execute("delete from result where vm='o3'"), loses('o3', 0.005)
assert first('o3') == larger, 'the flight with most towns goes out first, and to a VM whose host takes nothing'
db.execute('rollback to towns'), db.execute('release towns')
had = line.tools()
line.tools(round={'commit': 'u', 'data': 'd', 'program': 'q'}, ahead={'commit': 'v', 'data': 'd', 'program': 'p', 'at': 1, 'due': time.time() - 30})
may = lambda vm: bool(queue.ahead(db, vm, False, time.time()))
assert [may(vm) for vm in ('o2', 'o3')] == [False, True], 'VMs with a slow processor do not get ready for a check that others fly'
line.tools(ahead={**line.tools()['ahead'], 'due': time.time() - 61})
db.execute("insert into handed(at, vm, flight, language, n) values(?,'o3','f','check',9)", (time.time(),))
assert not may('o2'), 'not while others take its flights'
db.execute("update handed set at=at - 21 where vm='o3' and language='check'")
assert may('o2'), 'but when nobody else has come they do, so that it never stands still'
db.execute("delete from handed where vm='o3' and language='check'"), db.execute('update vm set ahead=null')
line.tools(**{'round': None, 'ahead': None, **had})
db.execute('delete from version where id=9')
db.execute('update vm set result=null')
assert queue.of_check(db, {}, 'fresh0', {'id': 9, 'program': 'p', 'name': 'v'}), 'unless there are no others'
db.execute("delete from run where language='check'")

# A flight in which C++ does not repeat waits, and goes on when C++ is steady after all
KEY = '30-' + 'a' * 24 + 't' * 12
db.execute("delete from run where flight='u'"), line.tools(next=None)
db.executemany("insert into run(flight, language, n, key, state) values('u',?,?,?,'waiting')", [('cpp', 5, KEY), ('odin', 5, KEY)])
line.right, line.off, had = lambda *a: {}, lambda *a: '', (line.right, line.off)


def cpp_flew(wrong, right_, one=None):
    db.execute("delete from unused where flight='u'"), db.execute("delete from result where flight='u'")
    db.executemany("insert into unused(at, flight, language, n, key, vm, how, numbers) values(1,'u','cpp',?,?,?,'wrong','{}')", [(n, KEY, one or f'w{n}') for n in range(wrong)])
    db.executemany("insert into result(at, flight, language, n, key, vm) values(1,'u','cpp',?,?,?)", [(n, KEY, f'r{n}') for n in range(right_)])
    line.limit(db, 'u', 'cpp', KEY)
    return {s for s, in db.execute("select state from run where flight='u'")}


assert cpp_flew(1, 1) == {'waiting'} and cpp_flew(2, 9) == {'failed'} and line.unsteady(db) == {'u'}, 'nobody is measured where C++ does not repeat'
assert cpp_flew(2, 20) == {'waiting'} and not line.unsteady(db), 'all go on when it is steady after all'
assert cpp_flew(3, 2, 'w') == {'waiting'} and not line.unsteady(db), 'one VM that draws it wrong each time is one vote'
line.right, line.off = had
db.execute("delete from run where flight='u'")

# Another VM takes the repeat of a wrong run, and what most VMs draw is right, not what most runs draw
db.execute('savepoint votes')
for table in ('run', 'result', 'unused'):
    db.execute(f'delete from {table}')
db.executemany("insert into run(flight, language, n, key, program, track, towns, state) values('u',?,?,?,?,'t','',?)", [(l, n, KEY, l, 'waiting' if n else 'done') for l in ('cpp', 'odin') for n in range(3)])
drew = lambda vm, mark, n: db.execute("insert into result(at, flight, language, n, key, vm, numbers) values(1,'u','cpp',?,?,?,?)", (n, KEY, vm, json.dumps({'marks': [mark], 'kept': mark})))
drew('good', 'usual', 0)
gets = lambda vm: {(r['language'], r['n'] >= line.BESIDE) for r in queue.pick(db, {}, vm, False, None)}
assert gets('good') == gets('odd') == gets('new') == {('cpp', False), ('odin', False)}, 'nothing was wrong: all may fly it'
db.execute("insert into unused(at, flight, language, n, key, vm, how, numbers) values(1,'u','cpp',1,?,'odd','wrong','{}')", (KEY,))
assert gets('odd') == set(), 'it drew C++ wrong, so it has nothing to measure the others against'
assert gets('good') == {('cpp', True), ('odin', False)}, 'it has flown C++, which does not vote twice. It may fly the other language'
assert gets('new') == {('cpp', False), ('odin', False)}, 'the repeat goes to a VM that has not flown it'
db.execute("update unused set language='odin'")
assert gets('odd') == {('cpp', False)} and gets('good') == {('cpp', False), ('odin', False)}, 'the same for another language, but C++ goes on'
drew('odd', 'rare', 1), drew('odd', 'rare', 2), drew('odd', 'rare', 3), drew('new', 'usual', 4)
assert line.right(db, 'u', KEY)['marks'] == ['usual'], 'two VMs against one that flew three times'
db.execute('rollback to votes'), db.execute('release votes')

# A check keeps the pictures that most VMs drew, not those of the VM that was the first to end. Here one brings odd ones and two that come later the usual ones
db.execute('savepoint most')
check('m1'), check('m2')
line.check({'commit': 'm3', 'committed': 1, 'code': 'm3', 'program': sha('m2'), 'asked': time.time(), 'maps': [], 'against': 'm2', 'trial': False})  # the very same program as m2
db.execute("update version set against='m1' where name='m2'")
of = {name: dict(db.execute("select run.* from run join version on version.id=run.n where language='check' and name=? and flight not like 'views%' order by flight limit 1", (name,)).fetchone()) for name in ('m1', 'm2')}


def draws(version, vm, mark, video):
    queue.take(db, {k: of[version][k] for k in ('flight', 'language', 'n', 'key', 'program', 'track')}, vm, {'noise': 0, 'marks': [mark], 'size': [1, 1]}, 1, vm, video, '', time.time())
    return line.look(db, version, of[version]['flight'], of[version]['track'])


odd, usual = (hashlib.sha256(b).hexdigest() for b in (b'odd', b'usual'))
assert draws('m1', 'vm1', 'odd', b'odd') == {'marks': ['odd'], 'kept': odd}
assert draws('m1', 'vm2', 'usual', b'usual')['kept'] == odd, 'of equals the first'
assert draws('m1', 'vm2', 'usual', b'usual')['kept'] == odd, 'one VM has one vote'
assert draws('m1', 'vm3', 'usual', b'usual') == {'marks': ['usual'], 'kept': usual}, 'two against one'
assert draws('m2', 'vm4', 'usual', b'') == {'marks': ['usual'], 'kept': usual}, 'the same pictures are not sent again'
db.execute("update result set numbers=json_patch(numbers, ?) where flight=? and language='check'", (json.dumps({'instructions': 5, 'cpu': 'x'}), of['m2']['flight']))
assert line.look(db, 'm3', of['m2']['flight'], of['m2']['track']) == line.look(db, 'm2', of['m2']['flight'], of['m2']['track']) != None, 'a check whose flights an earlier one flew with the very same program has its pictures'
cost_of = lambda name: line.spent(db, db.execute('select id from version where name=?', (name,)).fetchone()[0], 'instructions')
assert cost_of('m3') == cost_of('m2') != {}, 'and its cost'
of['m2']['n'] = 0
assert draws('m2', 'vm5', 'usual', b'')['kept'] == usual, 'a version that is forgotten harms nobody'
db.execute('rollback to most'), db.execute('release most')
for name in (odd, usual):
    os.remove(f'{HOME}/right/{name}')

# The keeper brings new code to all VMs only when it has passed
did, has, files = [], {'code': '', 'next': None, 'checks': False}, {'line.py': b'a', 'worker.py': b'b'}
CODE = sha('ab')
run.update(git=lambda *a, **k: files[a[-1].rsplit('/', 1)[1]], line=lambda private, *a: did.append(' '.join(a)) or has if a[0] == 'try' else has, send=lambda *a: did.append(a[2]))
keeper = run['Releases']()


def may(**now):
    did.clear(), has.update(now)
    return keeper.proven({'BENCH_VM': 'q'}, 'c'), did[:]


assert may(code=CODE) == (True, []), 'the same queue needs no trial'
assert may(code='old') == (False, ['try', 'bench/next', f'try {CODE}']), 'new code is tried beside the old one'
assert may(next={'code': CODE, 'passed': None, 'why': ''}) == (False, []), 'it waits'
assert may(next={'code': CODE, 'passed': True, 'why': ''}, checks=True) == (False, []), 'not while a check flies'
assert may(next={'code': CODE, 'passed': True, 'why': ''}, checks=False) == (True, []), 'then all get it'
assert may(next={'code': CODE, 'passed': False, 'why': ''}) == (False, []), 'or the old one stays'
# worker.py: when memory runs out beside another player, the whole job flies again and each run alone
os.environ.update(CPUW_QUEUE='https://none', CPUW_COOKIE='')
with open(f'{HERE}/worker.py') as f:
    worker = {'__file__': f'{HERE}/worker.py', '__name__': 'worker'}
    exec(compile(f.read().split("if sys.argv[1:2] != ['fetch']:")[0], 'worker', 'exec'), worker)
flown, told, draws_now = [], [], {}


class Player:
    all = {}

    def __init__(self, sha, towns, folder):
        self.sha, self.towns, self.it, self.flew, self.errors = sha, towns, type('It', (), {'poll': lambda self: None})(), [], __file__
        Player.all[sha] = self

    def wait(self):
        pass

    def stop(self):
        Player.all.pop(self.sha, None)

    def fly(self, line):
        flown.append((self.sha, len(Player.all)))
        if self.sha == 'odin' and len(Player.all) > 1:
            self.stop()
            return {'error': 'the player ended with -9: no memory'}
        return dict(draws_now)


class Now:
    def submit(self, do, *args):
        return self

    def result(self):
        return False

    def done(self):
        return True


worker.update(Player=Player, KEEP=HOME, cpu='', started=type('Yes', (), {'result': lambda self: True})(), check=lambda list: Now(), files=lambda list: [], keep=lambda *a: 'x', say=lambda path, sent=b'', **more: told.append(more) if path == '/result' else {'go': True})
assert worker['do'](job := {'job': 'j', 'data': 'd', 'pictures': 30, 'right': {'marks': ['a', 'b'], 'kept': None}, 'runs': [{'n': 0, 'flight': 'f', 'language': l, 'program': l, 'track': 't', 'towns': ['a']} for l in ('cpp', 'odin')]})
assert flown == [('cpp', 2), ('odin', 2), ('cpp', 1), ('odin', 1)], flown
assert [(t['run']['language'], 'error' in t['numbers'], bool(t['numbers']['beside'])) for t in told] == [('cpp', False, True), ('odin', False, True)], 'both say that they flew alone'
worker['compare'] = lambda *a: b'film'
draws_now['marks'], told[:] = ['a', 'x'], []
assert worker['do'](job) and ['odd' in t['numbers'] for t in told] == [True, False], 'C++ that draws something else sends the log of its player'
assert told[0]['numbers']['odd']['flew'] == ['f'], 'and which flights the same process flew before'
log = told[0]['numbers']['odd']['log']
draws_now['marks'], told[:] = ['a', 'b'], []
assert worker['do'](job) and not any('odd' in t['numbers'] for t in told), 'others send none'

# Of a C++ run with one or two wrong pictures all is kept, but only of the last ones
db.execute('savepoint odds'), os.makedirs(f'{HOME}/right', exist_ok=True)
db.execute("insert into vm(name, first, heard) values('strange', 1, 1)")
with open(f'{HOME}/right/best', 'wb') as f:
    f.write(b'best')


def strange(*marks, at=0):
    line.odd(db, {'flight': 'z', 'language': 'cpp', 'n': 1}, numbers := {'marks': list(marks), 'odd': {'flew': ['y'], 'log': log}}, KEY, b'film', 'strange', at)
    assert 'odd' not in numbers, 'it does not go into the table'
    return sorted(os.listdir(f'{HOME}/odd')) if os.path.exists(f'{HOME}/odd') else []


kept = lambda vm: db.execute("insert into result(at, flight, language, n, key, vm, numbers) values(1,'z','cpp',0,?,?,?)", (KEY, vm, json.dumps({'marks': ['a', 'b', 'c'], 'kept': 'best'}, separators=(',', ':'))))
assert kept('v1') and strange('a', 'b', 'x') == [], 'one VM against one says nothing'
assert kept('v2') and strange('a', 'b', 'c') == strange('x', 'x', 'x') == [], 'neither right pictures nor many wrong ones'
assert strange('a', 'b', 'x') == ['01-01-000000-z-range']
assert {name: open(f'{HOME}/odd/01-01-000000-z-range/{name}', 'rb').read() for name in ('film', 'right')} == {'film': b'film', 'right': b'best'} and open(f'{HOME}/odd/01-01-000000-z-range/player.log').read() == open(__file__).read()
assert [len(strange('a', 'b', 'x', at=i)) for i in range(1, 25)][-1] == line.CASES and not os.path.exists(f'{HOME}/odd/01-01-000000-z-range'), 'the oldest go'
db.execute('rollback to odds'), db.execute('release odds'), os.remove(f'{HOME}/right/best')

# The objects of C++: two VMs share what is missing, all arrive, and nobody stays behind
mini = f'{HOME}/mini'
for d in ('benchmark', 'game/scene', 'game/places', 'bin', 'out/objects', 'out/work'):
    os.makedirs(f'{mini}/{d}')
with open(f'{HERE}/share.py') as f, open(f'{mini}/benchmark/share.py', 'w') as g:
    g.write(re.sub(r'(?m)^(MANY|ROOM) = .*', lambda m: f"{m[1]} = {dict(MANY=3, ROOM=2)[m[1]]}", f.read()))  # few VMs, and small ones
for path, text in {'benchmark/player.cpp': '', 'game/places/places.json': '{"places": [{"name": "town"}, {"name": "ship"}], "controls": []}', 'rattle': '', 'bin/dpkg-query': '#!/bin/sh\n', 'bin/ssh': f'#!/bin/sh\nmkdir -p {mini}/away; cd {mini}/away; for last; do :; done; exec sh -c "$last"\n', 'game/build.py': '''
import json, os, shutil, subprocess, tempfile, time
GAME = os.path.dirname(os.path.abspath(__file__)); OUT = os.path.dirname(GAME) + '/out'; RATTLE = os.environ['RATTLE']
load = lambda path: json.load(open(f'{GAME}/{path}'))
tree = lambda folder: {}
run = lambda cmd, d: subprocess.run(cmd, cwd=d, check=True)
def step(name): return {}, [name], lambda d: run(['sh', '-c', 'sleep ' + os.environ.get('LONG', '1') + '; [ -e ../../../../bad ] && exit 1; echo ' + name + ' | tee -a ../../../log > out.o'], d)
steps = lambda: {n: step(n) for n in ('town', 'ship', 'cable', 'deal')}
player = lambda: step('player')
def make_object(name, command, files, make, inputs=()):
    with tempfile.TemporaryDirectory(dir=f'{OUT}/work') as d:
        make(d)
        shutil.move(f'{d}/out.o', f'{OUT}/objects/{name}')
    return name
''', 'build.py': '''
import concurrent.futures as cf, sys
sys.path.insert(0, 'benchmark')
import share
with share.Shared():
    s = share.steps()
    with cf.ThreadPoolExecutor(9) as pool:
        print(sorted([pool.submit(share.game.make_object, 'scene-sky', [['sh', '-c', 'echo sky > out.o'], ''], {}, None).result(), *pool.map(lambda n: share.game.make_object(n, *s[n][1:2], *s[n][:1], s[n][2]), s)]))
'''}.items():
    os.makedirs(f'{mini}/out/stage2', exist_ok=True)
    with open(f'{mini}/' + ('out/stage2/rattle' if path == 'rattle' else path), 'w') as f:
        f.write(text)
for name in ('dpkg-query', 'ssh'):
    os.chmod(f'{mini}/bin/{name}', 0o755)
there = {**os.environ, 'RATTLE': f'{mini}/out', 'PATH': f"{mini}/bin:{os.environ['PATH']}"}


def share(**more):
    helps = subprocess.Popen([sys.executable, 'benchmark/share.py'], cwd=mini, env=there)
    made = subprocess.run([sys.executable, 'build.py'], cwd=mini, env={**there, **more}, capture_output=True, text=True, timeout=60)
    assert helps.wait(20) == -9, made
    return made


made = share()
assert made.stdout == "['cable', 'player', 'scene-sky', 'ship', 'town']\n", made
assert all(open(f'{mini}/out/objects/{n}').read() == n.removeprefix('scene-') + '\n' for n in ('cable', 'player', 'scene-sky', 'ship', 'town')) and not os.path.exists(f'{mini}/out/meet')
made = share(LONG='3', BENCH_HELPERS='user@[a]')
assert made.returncode == 0 and os.path.exists(f'{mini}/away/at/out/log'), f'a VM that reaches nobody makes some of them too: {made}'
open(f'{mini}/bad', 'w').close()
made = share()
assert made.returncode and 'returned non-zero' in made.stderr, 'an object that does not compile ends the build'
# What cleans up leaves a version alone that somebody ordered to keep, also when its flights are flown no more, and forgets others as old
base = line.database()
for table in ('version', 'run', 'result'):
    base.execute(f'delete from {table}')
os.makedirs(f'{HOME}/right', exist_ok=True)
for i, name in enumerate(('kept', 'gone', *(f'late{k}' for k in range(line.CHECKS)))):
    program = f'{i:012}' * 5
    base.execute("insert into version(id, name, program, asked, trial) values(?,?,?,?,0)", (i + 1, name, program, i + 1))
    base.execute("insert into run(flight, language, n, key, state) values('f', 'check', ?, ?, 'done')", (i + 1, line.key_of(program, program, 'old track' * 3)))
    base.execute("insert into result(at, flight, language, n, key, numbers) values(1, 'f', 'check', ?, ?, ?)", (i + 1, line.key_of(program, program, 'old track' * 3), json.dumps({'kept': name, 'marks': []})))
    open(f'{HOME}/right/{name}', 'w').close()
    os.utime(f'{HOME}/right/{name}', (1, 1))
line.tools(whole=['kept'])
line.tidy(base, [], set())
assert os.listdir(f'{HOME}/right') == ['kept']
line.forget(base, 2)
assert [[r[0] for r in base.execute(f'select {what} order by 1')][:2] for what in ('id from version', "n from run where language='check'")] == [[1, 3]] * 2
line.tools(whole=[])
line.tidy(base, [], set())
assert os.listdir(f'{HOME}/right') == []

# Every command whose answer the keeper reads as JSON has to print one: on 2 January one that printed nothing held up all checks
with open(f'{HERE}/run') as f, open(f'{HERE}/line.py') as g:
    parts = dict(re.findall(r"if do == '(\w+)':\n(.*?)(?=\n    (?:el|else))", g.read(), re.S))
    for name in {*re.findall(r"\bline\((?:self\.)?private, '(\w+)'", f.read())}:
        assert 'print(' in parts[name], f'line.py {name} says nothing'

print('all rules hold')
