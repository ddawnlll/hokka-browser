"""Independent CPU semantics checks; not a performance benchmark."""
import unittest

def over(s, d):
    return tuple(s[i] + (1 - s[3]) * d[i] for i in range(4))

def opacity(c, a):
    return tuple(v * a for v in c)

def rect(p, w, h, l, top):
    x, y = p
    k = l*17 + (31 if top else 0)
    left, upper = k%13*w//40, (k*3)%11*h//40
    right = min(w, left + w*(5 if top else 7)//8)
    lower = min(h, upper + h*(6 if top else 7)//8)
    if not (left <= x < right and upper <= y < lower):
        return (0.,)*4
    a = .75 if top else .625
    return ((k+1)%7/6*a, (k+3)%11/10*a, (k+5)%13/12*a, a)

def group(p,w,h,l,c):
    return opacity(over(rect(p,w,h,l,True),over(c,rect(p,w,h,l,False))), .55+.1*(l%4))

def recursive(p,w,h,depth,l=0):
    if l == depth: return (0.,)*4
    return group(p,w,h,l,recursive(p,w,h,depth,l+1))

def fused(p,w,h,depth):
    c=(0.,)*4
    for l in reversed(range(depth)): c=group(p,w,h,l,c)
    return c

def materialized(w,h,depth):
    child=[(0.,)*4]*(w*h)
    for l in reversed(range(depth)):
        child=[group((i%w,i//w),w,h,l,c) for i,c in enumerate(child)]
    return child

class TestSemantics(unittest.TestCase):
    def test_transparent_identity(self):
        self.assertEqual(over((0,0,0,0),(.3,.1,.2,.5)),(.3,.1,.2,.5))
    def test_group_not_child_opacity(self):
        red,blue=(1.,0.,0.,1.),(0.,0.,1.,1.)
        self.assertEqual(opacity(over(blue,red),.5),(0,0,.5,.5))
        self.assertNotEqual(opacity(over(blue,red),.5),over(opacity(blue,.5),opacity(red,.5)))
    def test_three_paths(self):
        for w,h in [(1,1),(9,7),(31,17)]:
            for depth in (1,2,3,8,32):
                m=materialized(w,h,depth)
                for i,c in enumerate(m):
                    p=i%w,i//w
                    self.assertEqual(c, fused(p,w,h,depth))
                    self.assertEqual(c, recursive(p,w,h,depth))
                    self.assertAlmostEqual(over(c,(1,1,1,1))[3],1.)
if __name__=='__main__': unittest.main(verbosity=2)
