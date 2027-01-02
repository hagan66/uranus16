import base64,http.server,threading,functools
from playwright.sync_api import sync_playwright
H=functools.partial(http.server.SimpleHTTPRequestHandler,directory='site'); http.server.SimpleHTTPRequestHandler.log_message=lambda *a:None
srv=http.server.ThreadingHTTPServer(('127.0.0.1',8125),H); threading.Thread(target=srv.serve_forever,daemon=True).start()
W=base64.b64encode(open('build/editor/synth.wasm','rb').read()).decode(); bad=[]
def ck(c,t): print(("ok   " if c else "FAIL ")+t); c or bad.append(t)
FAKE='''window.__in={onmidimessage:null,name:"Felucca",id:"i"};let q=[];
window.__boot=(async()=>{const x=(await WebAssembly.instantiate(Uint8Array.from(atob("%s"),c=>c.charCodeAt(0)),{})).instance.exports;x.jp_init();window.fm=x;let t=0;
setInterval(()=>{t+=18;x.jp_tick(t);x.jp_render(1024);for(const m of q.splice(0))x.jp_midi(...m);x.jp_draw(0);const n=x.t_n(),b=[...new Uint8Array(x.memory.buffer,x.t_q(),n)];for(let i=0;i<n;i+=3)window.__in.onmidimessage&&window.__in.onmidimessage({data:b.slice(i,i+3)})},18)})();
navigator.requestMIDIAccess=async()=>({inputs:new Map([["i",window.__in]]),outputs:new Map([["o",{id:"o",name:"Felucca",send:m=>q.push([...m])}]]),onstatechange:null});
window.shot=()=>{const x=fm;x.jp_draw(1);const f=new Uint16Array(x.memory.buffer,x.jp_fb(),240*240),c=document.createElement("canvas");c.width=c.height=240;const g=c.getContext("2d"),d=g.createImageData(240,240);for(let i=0;i<57600;i++){const v=f[i];d.data.set([(v>>11)*8,(v>>5&63)*4,(v&31)*8,255],i*4)}g.putImageData(d,0,0);return c.toDataURL().split(",")[1]};'''%W
with sync_playwright() as p:
    b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox']); c=b.new_context(viewport={'width':1280,'height':900}); c.add_init_script(FAKE); g=c.new_page(); errs=[]; g.on('pageerror',lambda e:errs.append(str(e)))
    g.goto('http://127.0.0.1:8125/editor.html'); g.wait_for_function('window.uranusEd&&window.fm'); w=lambda ms=450:g.wait_for_timeout(ms)
    shot=lambda n:open(f'build/editor/fm_{n}.png','wb').write(base64.b64decode(g.evaluate('shot()')))
    cur=lambda:g.evaluate('fm.jp_cur()'); st=lambda:g.inner_text('#st'); ENC=int(open('build/editor/enc').read()); SAVE=int(open('build/editor/save').read())
    HARD=lambda:g.evaluate('fm.jp_rh_at(177)')>127; KIT=lambda:g.locator('#kit button[aria-pressed=true]').text_content(); g.evaluate('fm.jp_rh(177,fm.jp_rh_at(177)|128)'); ck(KIT()=='SOFT' and HARD(),'(FM-1 har HARD, editorn SOFT)')
    g.evaluate('fm.jp_sound(9)'); w(100); g.click('#midi'); w(); ck(KIT()=='HARD' and HARD(),'ansluten: editorn visar det kit som FM-1 har'); ck(cur()==0,'koppla in: synten väljer editorns ljud (plats %d)'%(cur()+1)); shot('1')
    g.select_option('#sound','60'); w(); ck(cur()==60,'byt ljud i editorn: synten på plats %d'%(cur()+1)); shot('2')
    g.evaluate(f'fm.jp_ui({ENC},1)'); w(700); ck(g.evaluate('uranusEd.S.slot')==61 and g.input_value('#name')==g.evaluate('document.querySelector("#sound").selectedOptions[0].textContent').split('  ')[1],'PRESETS på synten: editorn visar '+g.input_value('#name')+' / '+st())
    ck(g.evaluate('''()=>{const E=uranusEd;return [...new Uint8Array(fm.memory.buffer,fm.jp_slot(61),E.PAR.length)].join()===E.S.v.join()}'''),'med exakt samma värden')
    g.fill('#name','ROBERTS LEAD'); g.click('[aria-label="VCO-1 WAVE"] button:has-text("SQR")'); g.click('#keep'); w(); shot('3'); ck(cur()==61,'omdöpt och ändrat: samma plats')
    g.select_option('#sound','20'); w(); g.select_option('#sound',index=0); w(); shot('4')
    ck(g.input_value('#name')=='ROBERTS LEAD','eget ljud ur biblioteket')
    g.evaluate(f'fm.jp_ui({SAVE},0)'); w(100); shot('5'); g.evaluate(f'fm.jp_ui({SAVE},0)'); w(); ck(cur()==101,'SAVE två gånger: plats %d'%(cur()+1)); shot('6')
    ck(g.evaluate('''()=>{let s="";for(const c of new Uint8Array(fm.memory.buffer,fm.jp_name(101),12))s+=String.fromCharCode(c);return s}''')=='ROBERTS LEAD','med namnet')
    g.evaluate(f'fm.jp_ui({ENC},-1)'); w(700); g.evaluate(f'fm.jp_ui({ENC},1)'); w(700); ck(g.evaluate('uranusEd.S.lib')!=None and g.input_value('#name')=='ROBERTS LEAD','valt på synten igen: editorn hittar det i biblioteket')
    g.select_option('#sound','5'); w(); g.click('#undo'); w(); ck(cur()==101,'ångra: synten tillbaka på %d'%(cur()+1))
    # what came with 1.1, there and back, and kept
    P=lambda i:g.evaluate('i=>uranusEd.PAR.findIndex(p=>p.id===i)',i); g.select_option('#sound','4'); w(); g.evaluate('([a,b])=>{uranusEd.turn(a,99);uranusEd.turn(b,3)}',[P('PW2'),P('PWM2')]); w(900); ck('needs version' not in st(),'synten kan 1.1: '+st())
    g.fill('#name','BRED TVAA'); w(); g.evaluate(f'fm.jp_ui({SAVE},0)'); w(100); g.evaluate(f'fm.jp_ui({SAVE},0)'); w(); k=cur(); ck(g.evaluate('([k,a,b])=>{const u=new Uint8Array(fm.memory.buffer,fm.jp_slot(k),99);return u[a]===99&&u[b]===3}',[k,P('PW2'),P('PWM2')]),'sparat på synten med nya värden (plats %d)'%(k+1))
    g.evaluate(f'fm.jp_ui({ENC},-1)'); w(700); ck(g.evaluate('i=>uranusEd.S.v[i]',P('PWM2'))==0,'ljudet före: utan'); g.evaluate(f'fm.jp_ui({ENC},1)'); w(700); ck(g.evaluate('([a,b])=>[uranusEd.S.v[a],uranusEd.S.v[b]].join()',[P('PW2'),P('PWM2')])=='99,3','valt igen på synten: editorn får dem')
    # ENV-3 to the filter (1.2)
    g.select_option('#sound','4'); w(); g.evaluate('i=>uranusEd.turn(i,3)',P('VCFENV')); w(900); ck('needs version' not in st(),'synten kan 1.2: '+st()); g.fill('#name','FILTER TRE'); w(); g.evaluate(f'fm.jp_ui({SAVE},0)'); w(100); g.evaluate(f'fm.jp_ui({SAVE},0)'); w(); k=cur()
    ck(g.evaluate('([k,a])=>new Uint8Array(fm.memory.buffer,fm.jp_slot(k),99)[a]',[k,P('VCFE3')])==1,'ENV-3 till filtret sparat på synten (plats %d)'%(k+1)); g.evaluate(f'fm.jp_ui({ENC},-1)'); w(700); ck(g.evaluate('i=>uranusEd.S.v[i]',P('VCFE3'))==0,'ljudet före: utan'); g.evaluate(f'fm.jp_ui({ENC},1)'); w(700); ck(g.evaluate('i=>uranusEd.S.v[i]',P('VCFE3'))==1,'valt igen: med')
    # the drum kit, both ways
    tab=lambda n:g.locator('[role=tab]').filter(has_text=n).first.click(); tab('Rhythm'); g.click('#kit button:text-is("SOFT")'); w(); ck(not HARD() and KIT()=='SOFT','SOFT i editorn: också på FM-1'); g.click('#kit button:text-is("HARD")'); w(); ck(HARD() and KIT()=='HARD','HARD likaså'); g.screenshot(path='build/editor/kit.png')
    g.evaluate('fm.jp_rh(177,fm.jp_rh_at(177)&127)'); w(700); ck(KIT()=='SOFT' and not HARD(),'vridet på FM-1: editorn följer'); w(2500); ck(KIT()=='SOFT' and not HARD(),'och det står kvar'); tab('Everything')
    # a value that follows another's, turned on the synth: the editor has what the synth has, also after undo and redo
    import json; ENV,EDIT,KNOB=json.load(open('build/editor/ev')); ui=lambda e,n=0:(g.evaluate('([e,n])=>fm.jp_ui(e,n)',[e,n]),w(60)); PANEL='()=>{const E=uranusEd,u=new Uint8Array(fm.memory.buffer,fm.t_now(),E.PAR.length);return E.PAR.map((p,i)=>[p.id,u[i],E.S.v[i]]).filter(([k,a,b])=>a!==b).join(" ")}'
    eq=lambda t:ck(g.evaluate(PANEL)=='',t+': lika på båda '+g.evaluate(PANEL))
    for (k,t) in ((0,'ATTACK'),(1,'DECAY'),(2,'SUSTAIN'),(3,'RELEASE')):
        g.select_option('#sound','5'); w(); g.evaluate('fm.t_page(0)'); ui(ENV); ui(ENV); ui(ENV); v0=g.evaluate('uranusEd.S.v.join()'); ui(KNOB+k,1); w(300); ck(g.evaluate('i=>uranusEd.S.v[i]',P('A3'))>0,t+' på ENV-3 vriden på synten'); eq(t)
        g.click('#undo'); w(300); ck(g.evaluate('uranusEd.S.v.join()')==v0,t+': en ångring räcker'); eq(t+' ångrad'); g.click('#redo'); w(300); eq(t+' gjord om')
    for k in (2,3):
        g.select_option('#sound','47'); w(); g.evaluate('fm.t_page(0)'); ui(EDIT); ui(EDIT); ui(KNOB+k,1); w(300); ck(g.evaluate('i=>uranusEd.S.v[i]',P('PWM2'))>0,'VCO-2:s bredd vriden på synten'); eq('ratt %d'%(k+1)); g.click('#undo'); w(300); eq('ångrad')
    ck(not errs,'inga fel %s'%errs); g.screenshot(path='build/editor/e2e.png'); b.close()
print('KLART' if not bad else bad)
