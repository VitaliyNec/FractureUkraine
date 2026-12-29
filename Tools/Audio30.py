"""Run via Unreal Python commandlet. Original synthesized vehicle and mechanical effects."""
import math, random, os, struct, wave, unreal
root=unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())
rate=48000
def save(name, data, loop=False):
    path=os.path.join(root,name+'.wav')
    with wave.open(path,'wb') as w:
        w.setparams((1,2,rate,0,'NONE',''))
        w.writeframes(b''.join(struct.pack('<h',round(28700*math.tanh(x))) for x in data))
    task=unreal.AssetImportTask()
    for k,v in dict(filename=path,destination_path='/Game/RangeAudio',automated=True,save=True,replace_existing=False).items():
        task.set_editor_property(k,v)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    sound=unreal.EditorAssetLibrary.load_asset('/Game/RangeAudio/'+name)
    assert sound
    sound.set_editor_property('looping',loop)
    unreal.EditorAssetLibrary.save_loaded_asset(sound,False)
    unreal.log_warning('Audio30 OK '+name)
rng=random.Random(302)
for heavy in [False,True]:
    data=[]
    low=mid=0.
    for i in range(rate*2):
        t=i/rate
        a=math.tau*(32 if heavy else 44)*t+.042*math.sin(4*math.pi*t)+.025*math.sin(9*math.pi*t)
        n=rng.uniform(-1,1)
        low+=.026*(n-low)
        mid+=.148*(n-mid)
        pulse=(.5+.5*math.cos(a))**6
        tone=.26*math.sin(a)+.18*math.sin(2*a+.7)+.08*math.sin(a*.5)
        tone+=sum(.34*math.sin(j*a+j*j*.017)/j for j in range(3,16))
        data.append(tone+.52*low+(.23+(.95 if heavy else .6)*pulse)*(mid-low))
    save('Truck30' if heavy else 'Sedan30',data,True)
def click(t):
    x=0
    for off,hz,gain in [(0,1840,.8),(.011,900,.28),(.038,2520,.45),(.051,1160,.21)]:
        d=t-off
        if d>=0:x+=gain*(rng.uniform(-1,1)*math.exp(-650*d)+(.65*math.sin(math.tau*hz*d)+.3*math.sin(math.tau*hz*.37*d))*math.exp(-212*d))
    return x
save('Dry30',(click(i/rate) for i in range(7000)))
def step():
    n=0.
    for i in range(13000):
        t=i/rate
        n+=.064*(rng.uniform(-1,1)-n)
        yield (n*2.4+.32*math.sin(math.tau*t*(100-120*t)))*math.exp(-24*t)+n*math.exp(-48*abs(t-.085))
save('Boot30',step())
