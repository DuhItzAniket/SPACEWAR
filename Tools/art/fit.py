import json,sys
src=open('hero.py').read(); i=src.index('K=[('); K=eval(src[i+2:src.index(')]',i)+2])
def cr(K,t):
    n=len(K)-1; x=max(0,min(.999999,t))*n; i=int(x); u=x-i; p=[K[max(i-1,0)],K[i],K[i+1],K[min(i+2,n)]]; out=[]
    for a,b,c,d in zip(*p):
        m1=0 if (b-a)*(c-b)<=0 else 2*(b-a)*(c-b)/((b-a)+(c-b)); m2=0 if (c-b)*(d-c)<=0 else 2*(c-b)*(d-c)/((c-b)+(d-c))
        if i==0: m1=c-b
        if i==n-1: m2=c-b
        out.append((2*u**3-3*u*u+1)*b+(u**3-2*u*u+u)*m1+(-2*u**3+3*u*u)*c+(u**3-u*u)*m2)
    return out
def at(K,x):
    a,b=0.,1.
    for _ in range(40):
        m=(a+b)/2
        if cr(K,m)[0]>x: a=m
        else: b=m
    return cr(K,a)
def worst(K,W=.4,canopy=True):
    R=[]
    for r in json.loads(open('../../docs/design/SHIP.md',encoding='utf-8').read().split('```json')[1].split('```')[0]):
        w=9
        for k in range(9):
            x=r['x0']-W+(r['x1']-r['x0']+2*W)*k/8; _,_,z,hw,t,b,e=at(K,x)
            for y in(r['y0']-W,r['y1']+W):
                for h in(r['floor_z']-W,r['floor_z']+r['height']+W):
                    if canopy and r['name']=='Flight deck' and h>r['floor_z']: continue
                    q=(abs(y)/hw)**e+(abs(h-z)/(t if h>z else b))**e; w=min(w,1-q**(1/e))
        R.append((round(w,3),r['name']))
    return sorted(R)
if __name__=='__main__':
    w=worst(K); print('tightest rooms (share of half-size to spare, wall included):',w[:5]); print('ALL FIT' if w[0][0]>0 else 'DOES NOT FIT')
