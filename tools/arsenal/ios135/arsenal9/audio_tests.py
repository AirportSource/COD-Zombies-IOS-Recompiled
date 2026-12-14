"""Exercise all selectors and capture the actual game bus in a hidden client."""
from concurrent.futures import ThreadPoolExecutor
import runner as r
JOBS=[(f'bankTape{i}',min(6,58-i)*340+50,'640x360',i) for i in range(0,58,6)]
JOBS+=[(f'rapidEmptyTape{i}',950,'640x360',i) for i in (9,15,20)]
JOBS+=[(f'modeTape{i}',840,'640x360',i) for i in (33,47)]
JOBS+=[('sndDryTape',355,'640x360',0),('sndHoldTape',530,'640x360',2),
       ('sndDryTape8',355,'640x360',5),('rapidPartTape22',710,'640x360',22),
       ('rapidEmptyTape18',920,'640x360',18)]
JOBS+=[(f'rapidEmptyTape{i}',960,'640x360',i) for i in (8,37,29,23,53,46,19,49,2)]
JOBS+=[(f'rapidOneTape{i}',670,'640x360',i) for i in (24,25,54,55)]
if __name__=='__main__':
    r.exe=r.dest/'Lab.exe'
    with ThreadPoolExecutor(max_workers=3) as workers:
        list(workers.map(lambda args:r.test(*args),JOBS))
