"""Development comparison on losing positions grouped by opening family.
These openings can occur during PPO. They are not blind evaluation cases."""
import sys
import lab,turning,rally8
if __name__=='__main__':
    name,count,workers,limit=sys.argv[1:5]
    train,tune=rally8.split()
    overlap={r['source'].split('_')[0] for r in train}&{r['source'].split('_')[0] for r in tune}
    assert not overlap
    print('families train/dev',*[len({r['source'].split('_')[0] for r in rows}) for rows in (train,tune)],flush=True)
    turning.play(name,sys.argv[5:],tune[:int(count)],int(workers),int(limit))
