"""loop.py LOG.json STAGE SCORE "what changed" [PASS_MARK] : remembers every round and says KEEP, REVERT, PASS or CHANGE METHOD"""
import sys
if __name__=='__main__' and len(sys.argv)<5: sys.exit(__doc__)
import sys,json,os,datetime
def step(log,stage,score,what,mark=None,gain=.5,flat=3,most=8):
    D=json.load(open(log,encoding="utf8")) if os.path.exists(log) else {}; S=D.setdefault(stage,[]); best=max([r["score"] for r in S],default=None); better=best is None or score>best; real=best is None or score>=best+gain
    n=0
    for r in reversed(S):
        if r["real"]: break
        n+=1
    if mark is not None and score>=mark: v="PASS"
    elif not real and n+1>=flat or len(S)+1>=most: v="CHANGE METHOD"
    else: v="KEEP" if better else "REVERT"
    S.append(dict(time=datetime.datetime.now().isoformat(timespec="seconds"),score=score,change=what,real=real,verdict=v)); json.dump(D,open(log,"w",encoding="utf8"),indent=1,ensure_ascii=False); return v,len(S),best
if __name__=="__main__":
    a=sys.argv; v,n,b=step(a[1],a[2],float(a[3]),a[4],float(a[5]) if len(a)>5 else None); print(f"{v} | round {n} | score {a[3]} | best before {b}")
