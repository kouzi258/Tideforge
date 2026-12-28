"""Finish the focused tactical and travel evaluations one at a time."""
import os,subprocess,sys,time
from pathlib import Path
import lab
def run(*steps):
    if os.getenv('TF_QUIET')!='1':raise RuntimeError('Use quiet8.py')
    tasks={
        'wake':['wake8','wake'],
        'column':['column8','column'],
        'zoning':['zoning8','zoning'],
        'anchors':['anchors8'],
        'lifeboat':['yard8','lifeboat2'],
        'beach':['beach8','beach'],
        'anchorage':['anchorage8','anchorage'],
        'escortair':['escortair8','escortair'],
        'voyage':['logistics8','voyage'],
        'survey':['survey8','survey'],
        'cashout':['cashout8','cashout'],
        'blackout':['powerplay8','blackout'],
        'bridge':['bridge8','bridge'],
        'regatta':['regatta8','regatta'],
        'invoices':['invoices8','invoices'],
        'shorekit':['shorekit8','shorekit'],
        'siegecamp':['siegecamp8','siegecamp'],
    }
    for key in steps or tuple(tasks):
        script,*args=tasks[key]
        print(time.strftime('%Y-%m-%d %H:%M:%S'),key,flush=True)
        logfile=lab.HERE/'runs'/(key+'.log')
        with logfile.open('a',encoding='utf8') as out:
            result=subprocess.run([sys.executable,'-B','-u',str(lab.HERE/(script+'.py')),*args],
                 stdout=out,stderr=subprocess.STDOUT,cwd=lab.HERE.parent)
        print(time.strftime('%Y-%m-%d %H:%M:%S'),key,result.returncode,
              logfile.read_text('utf8',errors='replace')[-1400 if result.returncode else -380:],flush=True)
        result.check_returncode()
if __name__=='__main__':run(*sys.argv[1:])
