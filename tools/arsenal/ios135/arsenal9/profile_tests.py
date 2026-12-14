"""Run the per-item handling and matched gameplay checks against Lab.exe."""
from concurrent.futures import ThreadPoolExecutor
import runner as r
JOBS=[["paceFull0",3240,"640x360",0],["paceFull10",3240,"640x360",10],["paceFull20",3240,"640x360",20],["paceFull30",3240,"640x360",30],["paceFull40",3240,"640x360",40],["paceFull50",2604,"640x360",50],["paceAdsTapM",391,"640x360",1],["paceAdsTapG",391,"640x360",19],["paceAdsTapE",391,"640x360",36],["paceReload22",1610,"640x360",22],["paceReload5",1610,"640x360",5],["paceReload8",855,"640x360",8],["paceWalkP",380,"640x360",0],["paceWalkL",380,"640x360",8],["paceWalkS",380,"640x360",12],["paceLastTap",390,"640x360",1],["paceCancelTap",390,"640x360",1],["wave3900HPCompare22",4580,"640x360",22],["wave3900HPCompare52",4580,"640x360",52]]
if __name__=='__main__':
    r.exe=r.dest/'Lab.exe'
    with ThreadPoolExecutor(max_workers=3) as pool:
        list(pool.map(lambda args:r.test(*args),JOBS))
