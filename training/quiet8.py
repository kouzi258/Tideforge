"""Run one training command in a separate low-priority Windows resource group.
Limits are applied before starting the trainer, including to spawned referees.
The process tree never joins or reconfigures another user's job.
"""
import ctypes as c
from ctypes import wintypes as w
import subprocess,sys,os,time
from pathlib import Path

def settings():
    # A higher ceiling is opt-in per batch. The default is still the quiet mode.
    percent=int(os.environ.get('TF_CPU_PERCENT','9'))
    if not 1<=percent<=50:raise ValueError('TF_CPU_PERCENT must be 1..50')
    return percent*100

def choose_cores(ids,count,topology):
    """Prefer single-thread efficiency cores, then one primary lane per physical core."""
    spread=sorted(ids[-1-i*len(ids)//count]for i in range(count))
    if not topology or any(i not in topology for i in ids):return spread
    if len({topology[i][1]for i in ids})<2:return spread
    ordered=sorted(ids,key=lambda i:(topology[i][1],topology[i][0],i))
    first={}
    for i in ordered:first.setdefault(topology[i][0],i)
    picked=list(first.values())
    picked.extend(i for i in ordered if i not in picked)
    return sorted(picked[:count])

def topology():
    # GetSystemCpuSetInformation records may have different sizes. Only
    # interpret the fixed CPU-set prefix in this process's single group.
    import struct
    try:
        f=c.WinDLL('kernel32',use_last_error=True).GetSystemCpuSetInformation
        f.argtypes=[c.c_void_p,w.ULONG,c.POINTER(w.ULONG),w.HANDLE,w.ULONG]
        f.restype=w.BOOL
        size=w.ULONG()
        f(None,0,c.byref(size),None,0)
        if not 0<size.value<2**20:return {}
        raw=c.create_string_buffer(size.value)
        if not f(raw,len(raw),c.byref(size),None,0):return {}
        info={}
        off=0
        while off<size.value:
            length,kind=struct.unpack_from('<II',raw,off)
            if length<8 or off+length>size.value:return {}
            if kind==0:
                if length<20:return {}
                group,i,core,cache,node,eff=struct.unpack_from('<HBBBBB',raw,off+12)
                if group!=0 or i in info:return {}
                info[i]=(core,eff)
            off+=length
        return info
    except (AttributeError,OSError,struct.error):
        return {}

def configure(rate=900):
    if sys.platform!='win32':raise RuntimeError('The release referee requires Windows')
    if not 100<=rate<=5000:raise ValueError('Choose a CPU ceiling between 1 and 50 percent')
    kernel=c.WinDLL('kernel32',use_last_error=True)
    masktype=c.c_size_t
    def bind(name,result,*args):
        fn=getattr(kernel,name)
        fn.restype=result
        fn.argtypes=args
        return fn
    def checked(ok):
        if not ok:raise c.WinError(c.get_last_error())
        return ok
    process=bind('GetCurrentProcess',w.HANDLE)()
    priority=bind('SetPriorityClass',w.BOOL,w.HANDLE,w.DWORD)
    checked(priority(process,0x4000)) # BELOW_NORMAL_PRIORITY_CLASS
    def available():
        a,b=masktype(),masktype()
        checked(bind('GetProcessAffinityMask',w.BOOL,w.HANDLE,c.POINTER(masktype),c.POINTER(masktype))(process,c.byref(a),c.byref(b)))
        return a.value
    original=available()
    ids=[i for i in range(c.sizeof(masktype)*8) if original&(1<<i)]
    chosen=ids[-2:] if len(ids)>=12 else ids[-1:]
    if rate>900:
        count=min(len(ids),max(1,(len(ids)*rate+9999)//10000))
        chosen=choose_cores(ids,count,topology())
    mask=sum(1<<i for i in chosen)
    checked(bind('SetProcessAffinityMask',w.BOOL,w.HANDLE,masktype)(process,mask))
    if available()!=mask:raise RuntimeError('Cannot verify worker affinity')
    # A fixed local name prevents two independent training batches from
    # multiplying the CPU budget on the same desktop.
    new=bind('CreateJobObjectW',w.HANDLE,w.LPVOID,w.LPCWSTR)
    c.set_last_error(0)
    handle=checked(new(None,r'Local\TideforgeQuietTraining118'))
    if c.get_last_error()==183:raise RuntimeError('Another quiet training batch is running')
    class Rate(c.Structure):
        _fields_=[('flags',w.DWORD),('rate',w.DWORD)]
    settings=Rate(1|4,rate)
    setjob=bind('SetInformationJobObject',w.BOOL,w.HANDLE,c.c_int,w.LPVOID,w.DWORD)
    checked(setjob(handle,15,c.byref(settings),c.sizeof(settings)))
    verify=Rate()
    checked(bind('QueryInformationJobObject',w.BOOL,w.HANDLE,c.c_int,w.LPVOID,w.DWORD,w.LPVOID)(
        handle,15,c.byref(verify),c.sizeof(verify),None))
    if (verify.flags,verify.rate)!=(settings.flags,settings.rate):raise RuntimeError('CPU limit did not stick')
    checked(bind('AssignProcessToJobObject',w.BOOL,w.HANDLE,w.HANDLE)(handle,process))
    yes=w.BOOL()
    checked(bind('IsProcessInJob',w.BOOL,w.HANDLE,w.HANDLE,c.POINTER(w.BOOL))(process,handle,c.byref(yes)))
    if not yes.value:raise RuntimeError('Worker job unavailable')
    for key in ('OMP_NUM_THREADS','MKL_NUM_THREADS','OPENBLAS_NUM_THREADS','NUMEXPR_NUM_THREADS'):
        os.environ[key]='1'
    ceiling=min(8,len(chosen))if rate>900 else 2
    budget=max(1,min(ceiling,int(os.environ.get('TF_WORKERS','2'))))
    os.environ.update(PYTHONUTF8='1',PYTHONDONTWRITEBYTECODE='1',TF_QUIET='1',TF_WORKERS=str(budget))
    print('Training job',os.getpid(),'priority=below-normal','logical_cpus='+str(chosen),
          'cpu_ceiling=%.2f%%'%(rate/100),'worker_ceiling='+str(budget),flush=True)
    return handle

def measure():
    # GetSystemTimes includes idle time in kernel time. Compare samples
    # taken a few seconds apart to avoid polling performance counters.
    kernel=c.WinDLL('kernel32',use_last_error=True)
    idle,system,user=(c.c_ulonglong() for _ in range(3))
    if not kernel.GetSystemTimes(c.byref(idle),c.byref(system),c.byref(user)):
        raise c.WinError(c.get_last_error())
    return idle.value,system.value+user.value

def adjust(handle,rate):
    # This handle comes from configure() and represents just this process
    # tree. Never touch power plans, other compilers or unrelated programs.
    if not 100<=rate<=settings():raise ValueError('training ceiling')
    k=c.WinDLL('kernel32',use_last_error=True)
    config=(w.DWORD*2)(5,rate)
    if not k.SetInformationJobObject(w.HANDLE(handle),15,c.byref(config),8):
        raise c.WinError(c.get_last_error())
    now=(w.DWORD*2)()
    if not k.QueryInformationJobObject(w.HANDLE(handle),15,c.byref(now),8,None) or list(now)!=list(config):
        raise RuntimeError('Training limit did not update')

def throttle(previous,load,free,ceiling=900):
    if ceiling>900:
        if load>=.90:return min(previous,600),0
        if load>=.80:return min(previous,1500),0
        if load>=.70:return min(previous,2800),0
        if load>=.61 or free<3:return previous,free+1 if load<.61 else 0
        return min(ceiling,previous+400),0
    return _quiet(previous,load,free,ceiling)

def _quiet(previous,load,free,ceiling):
    next_rate,samples=_slow(previous,load,free)
    return min(ceiling,next_rate),samples

def _slow(previous,load,free):
    if load>=.80:return 100,0
    if load>=.62:return min(previous,260),0
    if load>=.45:return min(previous,500),0
    if free<3:return previous,free+1
    return min(900,previous+200),0

def guarded(cmd,job):
    rate=ceiling=settings()
    low=0
    prev=measure()
    proc=subprocess.Popen(cmd,creationflags=subprocess.BELOW_NORMAL_PRIORITY_CLASS)
    while True:
        try:return proc.wait(timeout=3)
        except subprocess.TimeoutExpired:pass
        try:
            current=measure()
            busy=1.-(current[0]-prev[0])/max(1,current[1]-prev[1])
            prev=current
            new,low=throttle(rate,busy,low,ceiling)
            if rate!=new:
                adjust(job,new)
                rate=new
                print('Training cap',time.strftime('%H:%M:%S'),'%.1f%%'%(rate/100),'system %.0f%%'%(100*busy),flush=True)
        except OSError as exc:
            # Measurement problems must not lift the verified original ceiling.
            print('Load reading failed',exc,flush=True)
            adjust(job,100)
            return proc.wait()

def supervise(job_pid):
    # Used only if a trainer was started by a previous version of quiet8.
    # Verify both the batch membership and an active process before adjustment.
    k=c.WinDLL('kernel32',use_last_error=True)
    k.OpenProcess.restype=w.HANDLE
    k.OpenJobObjectW.restype=w.HANDLE
    h=k.OpenJobObjectW(4|2,False,r'Local\TideforgeQuietTraining118')
    proc=k.OpenProcess(0x100000|0x1000,False,job_pid)
    is_member=w.BOOL()
    if not proc or not h or not k.IsProcessInJob(w.HANDLE(proc),w.HANDLE(h),c.byref(is_member)) or not is_member.value:
        raise RuntimeError('Not a member of this training group')
    prev=measure()
    rate=900
    adjust(h,rate)
    low=0
    while k.WaitForSingleObject(w.HANDLE(proc),3000)==258:
        current=measure()
        busy=1.-(current[0]-prev[0])/max(1,current[1]-prev[1])
        prev=current
        new,low=throttle(rate,busy,low)
        if new!=rate:
            adjust(h,new)
            rate=new
            print(time.strftime('%H:%M:%S'),int(busy*100),'cap',rate,flush=True)
    k.CloseHandle(w.HANDLE(h))
    k.CloseHandle(w.HANDLE(proc))

def main():
    args=sys.argv[1:]
    if not args:raise SystemExit('quiet8.py script.py [arguments]  or  quiet8.py --exec command [arguments]')
    job=configure(settings())
    if args[0]=='--check':
        args=['-c',"""import ctypes as c,os
k=c.WinDLL('kernel32',use_last_error=True)
h=k.OpenJobObjectW(4,False,'Local\\\\TideforgeQuietTraining118')
m=c.c_size_t()
n=c.c_size_t()
ok=c.c_int()
assert h and k.IsProcessInJob(c.c_void_p(-1),h,c.byref(ok)) and ok.value, (h,ok.value,c.get_last_error())
assert k.GetProcessAffinityMask(c.c_void_p(-1),c.byref(m),c.byref(n))
print('Child verified',hex(m.value),hex(k.GetPriorityClass(c.c_void_p(-1))))
"""]
    cmd=args[1:] if args[0]=='--exec' else [sys.executable,'-B','-u',*args]
    return guarded(cmd,job)
if __name__=='__main__':sys.exit(main())
