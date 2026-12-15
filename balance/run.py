from pathlib import Path
from itertools import combinations, permutations
from concurrent.futures import ThreadPoolExecutor
import subprocess, sys, random

root = Path(__file__).resolve().parent
exe = Path(sys.argv[1]).resolve() if len(sys.argv)>1 else root.parent/'build-alpha3'/'canopy_balance.exe'
jobs = []
def add(seed, atlas, quick, opponent, players):
    jobs.append(f"{len(jobs)} {seed} {atlas} {quick} {opponent} {players}\n")

for atlas in range(2):
    for quick in range(2):
        for i, pair in enumerate(permutations('012345',2)):
            for k in range(60):
                add(10000+k,atlas,quick,0,''.join(pair))
    for k in range(800):
        add(20000+k,atlas,0,0,'44')
    for n in (3,4):
        for group in combinations('012345',n):
            for k in range(25):
                for shift in range(n):
                    add(30000+100*n+k,atlas,0,0,''.join(group[shift:]+group[:shift]))
    for opp in range(4 if atlas else 1):
        for bot in '012345':
            for k in range(100):
                add(40000+k,atlas,0,opp,bot)
random.Random(112).shuffle(jobs)
def run(chunk):
    return subprocess.run([exe],input=''.join(chunk),capture_output=True,text=True,check=False)
with ThreadPoolExecutor(8) as pool:
    rows = []
    for result in pool.map(run,[jobs[i::8] for i in range(8)]):
        if result.returncode: raise RuntimeError(result.stderr)
        rows.extend(result.stdout.splitlines())
rows.sort(key=lambda s:int(s.split(',',1)[0]))
assert {int(line.split(',',1)[0]) for line in rows} == set(range(len(jobs)))
header = 'game,seed,atlas,quick,opponent,lineup,seat,order,bot,rounds,end,immediate,goals,win,winners,rival,rests,g1,p1,g2,p2,g3,p3,cards'
(root/'games.csv').write_text('\n'.join([header]+rows)+'\n',encoding='utf8')
print(len(jobs),'games',len(rows),'players')
