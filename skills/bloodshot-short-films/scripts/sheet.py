"""sheet.py FOLDER FROM TO STEP COLUMNS OUT.jpg : numbered pictures (f0.png, f1.png, ...) on one page"""
import sys
if __name__=='__main__' and len(sys.argv)<7: sys.exit(__doc__)
import cv2, sys, numpy as np
d, a, b, s, c, out = sys.argv[1], *map(int, sys.argv[2:6]), sys.argv[6]
w = 1920 // c; h = w * 9 // 16; r = []
for i in range(a, b, s):
    x = cv2.imread(f"{d}/f{i}.png")
    x = np.zeros((h, w, 3), np.uint8) if x is None else cv2.resize(x, (w, h), interpolation=cv2.INTER_AREA)
    r.append(cv2.putText(x, str(i), (5, 14), 0, .45, (0, 255, 255), 1))
while len(r) % c: r.append(r[0] * 0)
cv2.imwrite(out, np.vstack([np.hstack(r[i:i + c]) for i in range(0, len(r), c)]), [1, 88])
print(len(r), "pictures on", out)
