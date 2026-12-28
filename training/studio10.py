"""A small, isolated offline client. Existing game directories stay untouched."""
from pathlib import Path
import json,os,sys,tempfile,hashlib
import study10 as study
from chronoreport10 import FOLDER,save
ROOT=study.HOME
CLIENT=FOLDER/'实战'/'客户端'
SETUP=CLIENT.parent
DOC=SETUP/'试打说明.md'
NAMES=('续训前原版','关闭全部模型','仅主策略','仅辅助模型','仅规则与线性','本轮入选版')
ABOUT=('包括主策略、辅助网络、路线复核和线性评分。','停用所有模型，也会跳过一部分路线复核。','启用 PPO，关闭辅助模型和关联的执行路径。','恢复辅助模型与路线复核，主策略用原规则。','保留路线复核及海上远征的线性评分，去掉各神经网络。','开发复赛中选出的一个版本。验收结论另见研究报告。')
def manifest(final):
    keys=study.tasks(final)
    config=study.verify_tree(study.lab.ARENA,keys)
    assert keys==config['keys']
    targets={name:study.GFX.parent/name for name in ['Tideforge.exe','TideforgeMCP.exe','SDL3.dll']}
    targets.update({'LICENSE-SDL3.txt':ROOT/'LICENSE-SDL3.txt','LICENSE-nlohmann.txt':ROOT/'vendor/nlohmann/LICENSE.MIT',
                    'docs/指挥官手册.html':ROOT/'docs/指挥官手册.html'})
    for rel in [*config['files'],'profiles.json']:
        item=study.STUDY/rel
        targets['arena/study/'+rel]=item
        if rel.startswith('reference/'):targets['arena/'+rel.removeprefix('reference/')]=item
    assert all(p.is_file() and not p.is_symlink() and '..'not in Path(rel).parts and not Path(rel).is_absolute()
               for rel,p in targets.items())
    return keys,targets
def publish(final):
    keys,targets=manifest(final)
    marker=CLIENT/'study-client.json'
    prior={}
    if CLIENT.exists():
        assert not CLIENT.is_symlink() and marker.is_file(), 'unexpected target'
        prior=study.read(marker)['files']
        assert set(prior)<=set(targets)
        for rel,sha in prior.items():
            assert (CLIENT/rel).is_file()and study.digest(CLIENT/rel)==sha,'external edit '+rel
    SETUP.mkdir(exist_ok=True,parents=True)
    fresh=not CLIENT.exists()
    output=CLIENT.with_name('build-'+str(os.getpid()))if fresh else CLIENT
    if fresh:output.mkdir()
    assert output.resolve().is_relative_to(FOLDER.resolve())
    hashes={rel:study.digest(file)for rel,file in targets.items()}
    for rel,source in targets.items():
        assert (output/rel).resolve().is_relative_to(output.resolve())
        if prior.get(rel)!=hashes[rel]:
            assert rel in prior or not (output/rel).exists()
            save(output/rel,source.read_bytes())
        assert study.digest(output/rel)==hashes[rel]
    study.verify_tree(output/'arena',keys)
    save(output/marker.name,(json.dumps(dict(files=hashes,keys=keys,names=NAMES[:len(keys)]),indent=1,ensure_ascii=False)+'\n').encode('utf8'))
    if fresh:output.rename(CLIENT)
    print('Delivered offline client',len(hashes),'files',keys,flush=True)
def describe(final):
    keys=study.tasks(final)
    assert study.read(CLIENT/'study-client.json')['keys']==keys
    variants=['| 启动入口 | 录像子目录 | 策略 |','|---|---|---|']
    for i,key in enumerate(keys):
        link='%02d-%s.lnk'%(i+1,NAMES[i])
        assert (SETUP/link).is_file()
        variants.append(f'| [{link[:-4]}]({link}) | {key} | {ABOUT[i]} |')
    rows=['# 铸潮 · 实战比较','',
        '双击本文件夹里的编号快捷方式即可开战。默认双岬海峡，玩家海堤对岚翼，双方各 4,000。开启自动录像。窗口标题和暂停菜单可看版本。','',
        '先打 01 和 05，比较规则和线性估分都在时的神经网络效果。再打 04，就能看在辅助网络上增加 PPO 会发生什么。02 同时会改变部分执行路径。要复现旧的整体开关比较，用 01 和 02。','',
        *variants,'','## 自己试一组','',
        '- 同一对照尽量使用相同资金、出生点和地图。可以试墙后稳矿、控制中路驻军、绕海偷矿，或先藏起主力后转型。结果只用于人工复盘，不会自动进入训练。',
        '- 在开局后按 Esc 返回主菜单，从遭遇战设置切换阵营、地图和资金。保持最后一项领航对手即可继续使用当前版本。主菜单仍有五档可玩对手。',
        '- 结束或回到菜单后，打开「最近录像」子目录下的同号快捷方式，可直接重看这一版的上一局。游戏回放支持暂停、调速和拖动。','',
        '## 文件位置','',
        '- 本机试打录像在 %APPDATA%\\Tideforge\\Tideforge\\Arena\\Players\\Studies\\版本代号。存档在 %APPDATA%\\Tideforge\\Tideforge\\Saves\\Studies\\版本代号。普通版存档与录像保持原样。',
        '- 试打入口中途切换到常规难度或决战，录像会单独保存在该版本的 Other 下。回放文件内仍采用领航的通用标签。转交录像时请保留版本代号、.tfr 和同名战报。',
        '- 快捷方式只面向这台机器。手动启动可在「客户端」目录运行 Tideforge.exe --helm-study full --cash 4000，把 full 替换成表中的目录名。运行需要本机 PATH 中有 Python。','']
    save(DOC,'\n'.join(rows).encode('utf8'))
    print('Study instructions',DOC,flush=True)
if __name__=='__main__':
    assert os.environ.get('TF_QUIET')=='1'and __debug__
    {'publish':publish,'describe':describe}[sys.argv[1]]('--final'in sys.argv)
