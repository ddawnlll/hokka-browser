import sys
def load(p):
    d=open(p,'rb').read(); parts=[];i=0
    while len(parts)<4:
        while d[i:i+1].isspace(): i+=1
        j=i
        while not d[j:j+1].isspace(): j+=1
        parts.append(d[i:j]); i=j
    return int(parts[1]),int(parts[2]),d[i+1:]
a=load(sys.argv[1]); b=load(sys.argv[2])
if (a[0],a[1])!=(b[0],b[1]): print("size differs"); sys.exit()
w,h=a[0],a[1]; n=0; minx=miny=10**9; maxx=maxy=-1
for y in range(h):
    ra=a[2][y*w*3:(y+1)*w*3]; rb=b[2][y*w*3:(y+1)*w*3]
    if ra!=rb:
        for x in range(w):
            if ra[x*3:x*3+3]!=rb[x*3:x*3+3]:
                n+=1; minx=min(minx,x); maxx=max(maxx,x); miny=min(miny,y); maxy=max(maxy,y)
print(f"differing_pixels={n} of {w*h} bbox=({minx},{miny})-({maxx},{maxy})" if n else "identical")
