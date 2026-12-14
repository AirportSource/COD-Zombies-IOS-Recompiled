import runner
from concurrent.futures import ThreadPoolExecutor
import sys
runner.lab=True;runner.exe=runner.dest/'Lab.exe'
def go(k):
    tag,start,count,size=k
    try:runner.test(tag,(388 if tag.startswith('stride') else 940 if tag.startswith('reload') else (435 if tag.startswith('use') else 205))*count+75,size,start)
    except Exception as e:
        print('failed',tag,repr(e))
        raise
if 'build' in sys.argv:runner.make()
mode=sys.argv[1]
if mode=='box':
    runner.test('box1',2480)
    runner.test('boxLongPinnedAfter',9970,'400x225')
    runner.test('reloadKeep',1950,'480x270',28)
else:
    jobs=[(mode+str(i),i,min(10,58-i),('480x270' if mode.startswith(('stride','reload')) else '640x360')) for i in range(0,58,10)]
    with ThreadPoolExecutor(max_workers=3) as p:list(p.map(go,jobs))
