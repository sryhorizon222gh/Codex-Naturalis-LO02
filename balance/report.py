from pathlib import Path
from collections import defaultdict
from statistics import mean,stdev,median
import csv,math
root=Path(__file__).resolve().parent
with (root/'games.csv').open(encoding='utf8') as f:
    rows=list(csv.DictReader(f))
names=['随机','即时分','资源','目标','综合','空间']
decks=['Original','Atlas']
rivals=['Ranger','Tybor 简单','Tybor 标准','Tybor 困难']
matches=defaultdict(list)
for r in rows:
    for k in 'game seed atlas quick opponent seat order bot rounds end immediate goals winners rival rests p1 p2 p3'.split():
        r[k]=int(r[k])
    r['win']=float(r['win'])
    r['cards']=list(map(int,r['cards'].split()))
    r['n']=len(r['lineup'])
    r['deck']=decks[r['atlas']]
    r['name']=names[r['bot']]
    r['score']=r['immediate']+r['goals']
    r['mode']='快速' if r['quick'] else '经典'
    r['target']=rivals[r['opponent']]
    matches[r['game']].append(r)
for group in matches.values():
    n=group[0]['n']
    assert len(group)==n and sorted(r['order'] for r in group)==list(range(n))
    assert n==1 or abs(sum(r['win'] for r in group)-1)<.00001
    assert all(r['rounds']==len(r['cards'])+r['rests'] for r in group)
assert len(rows)==41600 and len(matches)==17800
def grouped(data,*keys):
    groups=defaultdict(list)
    for r in data: groups[tuple(r[k] for k in keys)].append(r)
    return groups
def avg(data,k): return mean(r[k] for r in data)
def pct(x): return f'{100*x:.1f}%'
def ci(data):
    # Cluster by seed: the same deal is used across seat rotations and opponents.
    vals=[avg(g,'win') for g in grouped(data,'seed').values()]
    d=1.96*stdev(vals)/math.sqrt(len(vals))
    return pct(mean(vals))+' ± '+f'{100*d:.1f}'
def line(*a): report.append('| '+' | '.join(map(str,a))+' |')
def title(text,cols):
    report.extend(['','## '+text,''])
    line(*cols.split())
    line(*['---']*len(cols.split()))
multi=[r for r in rows if r['n']>1]
duel=[r for r in multi if r['n']==2 and r['lineup']!='44']
mirror=[r for r in multi if r['lineup']=='44']
solo=[r for r in rows if r['n']==1]
report=['# V1.1.4 游戏平衡性实测','',f'共 {len(matches):,} 局，{len(rows):,} 条模拟玩家记录。并列平分胜场。± 后为按种子分组的近似 95% 区间半宽，单位为百分点。规则、方法与限制见 [实验说明](README.md)。','',f"全部对局中有 {sum(g[0]['end']==3 for g in matches.values())} 局因全员停滞结束，共休整 {sum(r['rests'] for r in rows)} 次。"]
title('双人同策略先手检验','牌组 经典综合镜像局 先手胜率 后手胜率 共享胜利局数')
for (deck,),g in grouped(mirror,'deck').items():
    first=[r for r in g if not r['order']]
    line(deck,len(first),ci(first),pct(1-avg(first,'win')),sum(r['winners']>1 for r in first))
title('双人异策略胜率','牌组 模式 随机 即时分 资源 目标 综合 空间')
for keys,g in grouped(duel,'deck','mode').items():
    line(*keys,*[ci([r for r in g if r['bot']==i]) for i in range(6)])
title('多人经典局胜率','牌组 人数 随机 即时分 资源 目标 综合 空间')
large=[r for r in multi if r['n']>2]
for keys,g in grouped(large,'deck','n').items():
    line(*keys,*[pct(avg([r for r in g if r['bot']==i],'win')) for i in range(6)])
title('单人胜率','牌组 对手 随机 即时分 资源 目标 综合 空间 综合均分 对手均分')
for keys,g in grouped(solo,'deck','target').items():
    b=[r for r in g if r['bot']==4]
    line(*keys,*[pct(avg([r for r in g if r['bot']==i],'win')) for i in range(6)],round(avg(b,'score'),2),round(avg(b,'rival'),2))
title('多人节奏与得分（不含镜像局）','牌组 模式 人数 局数 平均轮数 中位轮数 达分局 耗尽局 上限局 平均即时分 平均目标分 正面占比')
for keys,g in grouped(duel+large,'deck','mode','n').items():
    games=[r for r in g if not r['seat']]
    cards=[c for r in g for c in r['cards']]
    line(*keys,len(games),round(avg(games,'rounds'),2),median(r['rounds'] for r in games),
        *[sum(r['end']==i for r in games) for i in (1,2,0)],round(avg(g,'immediate'),2),round(avg(g,'goals'),2),pct(mean(c>0 for c in cards)))
title('多人经典局目标完成率（不含镜像局）','目标 Original样本 Original完成率 Original均分 Atlas样本 Atlas完成率 Atlas均分')
stats=defaultdict(list)
cards=defaultdict(lambda:[0,0])
for r in duel+large:
    if r['quick']: continue
    for i in '123': stats[r['g'+i],r['deck']].append(r['p'+i])
    for c in r['cards']: cards[r['deck'],abs(c)][int(c>0)]+=1
for name in sorted(set(k[0] for k in stats)):
    cells=[]
    for deck in decks:
        a=stats[name,deck]
        cells.extend([len(a),pct(mean(x>0 for x in a)) if a else '—',round(mean(a),2) if a else '—'])
    line(name,*cells)
with (root/'cards.csv').open('w',newline='') as f:
    w=csv.writer(f)
    w.writerow(['deck','cardId','back','front','front_share'])
    for key,(b,a) in sorted(cards.items()): w.writerow([*key,b,a,round(a/(a+b),5)])
title('各牌组正面使用率最低的五张牌（多人经典，排除镜像）','牌组 牌号 正面 背面 正面占比')
for deck in decks:
    items = [(a/(a+b),id,a,b) for (d,id),(b,a) in cards.items() if d==deck]
    assert len(items)==(72 if deck=='Original' else 80)
    for ratio,id,a,b in sorted(items)[:5]: line(deck,id,a,b,pct(ratio))
for (deck,mode),g in grouped(duel,'deck','mode').items():
    title(deck+' '+mode+'双人对战矩阵（行对列）','策略 '+' '.join(names))
    for i in range(6):
        line(names[i],*['—' if i==j else pct(avg([r for r in g if r['bot']==i and str(j) in r['lineup']],'win')) for j in range(6)])
(root/'report.md').write_text('\n'.join(report)+'\n',encoding='utf8')
