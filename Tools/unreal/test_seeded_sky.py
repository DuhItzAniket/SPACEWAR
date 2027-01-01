# Runs inside the live game: turns a star-system seed into a sky, tile by tile, and times it.
import unreal as u,time,os,random
OUT=os.environ.get('SPACEWAR_ART_WORK','C:/SpaceWarArt') + '/seed'; D='/Game/Rebuild/ArtTest'; log=open(OUT+'/run.txt','w')
def L(*a): log.write(' '.join(map(str,a))+'\n'); log.flush()
SEEDS=[0x5350414345574152,1001,777777,20270102]; W,H,TX,TY=4096,2048,32,16; st=dict(w=None,t=None,k=-1,phase='wait',n=0); R=u.RenderingLibrary; KM=u.MaterialLibrary
def world():
    for w in u.ObjectIterator(u.World):
        try:
            if u.GameplayStatics.get_player_controller(w,0): return w
        except Exception: pass
def lut(x,t):
    for (a,b),(c,d) in zip(t,t[1:]):
        if x<=c: return b+(d-b)*max(0,(x-a)/(c-a))
    return t[-1][1]
def recipe(seed):
    r=random.Random(seed); import math
    a=r.uniform(0,math.tau); R0=r.uniform(3.,11.); z=r.gauss(0,.16); ob=(R0*math.cos(a),R0*math.sin(a),max(-.5,min(.5,z))); pal=[((.28,.60,.69),(.90,.24,.27)),((.95,.85,.55),(.16,.52,.60)),((.60,.70,1.0),(.62,.22,.72)),((.45,.75,.70),(.95,.50,.16)),((.9,.75,.8),(.25,.34,.80))]; i,o=r.choice(pal)
    def dr():
        q=r.uniform(0,math.tau); b=r.gauss(0,.35); return (math.cos(b)*math.cos(q),math.cos(b)*math.sin(q),math.sin(b))
    return dict(Seed=seed%100000,Arms=r.choice((2,3,4,4,5)),Dust=r.uniform(.55,1.5),Peak=lut(R0,((2.9,5.8),(4.75,4.2),(7.6,1.53),(9.5,1.16),(11.5,1.04))),Haze=lut(R0,((2.9,.6),(4.75,.14),(7.6,.07),(9.5,.035),(11.5,.005))),GasGain=r.uniform(.09,.19),NebRad=r.choice((.25,.4,.55,.75)),Neb2Rad=r.choice((0,.2,.35)),NebGain=r.uniform(.03,.07)),dict(Obs=ob,NebDir=dr(),Neb2Dir=dr(),NebIn=i,NebOut=o)
def tick(dt):
    try:
        w=st['w'] or world()
        if not w: return
        if st['w'] is None:
            st['w']=w; st['t']=time.time()
            for c in('r.VSync 0','t.MaxFPS 0','r.ScreenPercentage 100','DisableAllScreenMessages'): u.SystemLibrary.execute_console_command(w,c)
            st['paint']=KM.create_dynamic_material_instance(w,u.load_asset(D+'/Materials/M_SkyPaint')); st['sky']=KM.create_dynamic_material_instance(w,u.load_asset(D+'/Materials/M_SkySeeded'))
            for a in u.GameplayStatics.get_all_actors_of_class(w,u.StaticMeshActor):
                if 'Sky' in a.static_mesh_component.static_mesh.get_name() or a.get_actor_scale3d().x>50: a.static_mesh_component.set_material(0,st['sky']); L('sky actor',a.get_name())
            return
        if st['phase']=='wait' and time.time()-st['t']>4: st['phase']='next'
        if st['phase']=='next':
            st['k']+=1
            if st['k']>=len(SEEDS): u.SystemLibrary.execute_console_command(w,'quit'); st['phase']='end'; return
            s,v=recipe(SEEDS[st['k']]); [st['paint'].set_scalar_parameter_value(a,float(b)) for a,b in s.items()]; [st['paint'].set_vector_parameter_value(a,u.LinearColor(*b,1)) for a,b in v.items()]
            st['rt']=R.create_render_target2d(w,W,H,u.TextureRenderTargetFormat.RTF_RGBA16F); st.update(n=0,phase='paint',p0=time.time(),mx=0.); st['sky'].set_scalar_parameter_value('Seed',float(s['Seed']%997)); L('seed',hex(SEEDS[st['k']]),s,v); return
        if st['phase']=='paint':
            st['mx']=max(st['mx'],dt); x,y=st['n']%TX,st['n']//TX; cv,size,cx=R.begin_draw_canvas_to_render_target(w,st['rt']); tw,th=W/TX,H/TY
            cv.draw_material(st['paint'],u.Vector2D(x*tw,y*th),u.Vector2D(tw,th),u.Vector2D(x/TX,y/TY),u.Vector2D(1/TX,1/TY)); R.end_draw_canvas_to_render_target(w,cx); st['n']+=1
            if st['n']>=TX*TY: L('painted in %.2fs, %d tiles, worst frame %.1f ms'%(time.time()-st['p0'],st['n'],1000*st['mx'])); st['sky'].set_texture_parameter_value('Gas',st['rt']); st.update(phase='settle',s0=time.time())
            return
        if st['phase']=='settle' and time.time()-st['s0']>2.2: u.SystemLibrary.execute_console_command(w,'HighResShot 1920x1080 filename="%s/seed_%d.png"'%(OUT,st['k'])); st.update(phase='shot',s0=time.time())
        if st['phase']=='shot' and time.time()-st['s0']>1.2: st['phase']='next'
    except Exception as e: L('ERR',repr(e)); st['phase']='end'; u.SystemLibrary.execute_console_command(st['w'],'quit')
u.register_slate_post_tick_callback(tick)
