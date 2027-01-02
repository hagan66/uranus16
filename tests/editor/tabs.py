# the editor's tabs: which controls show, their pictures (drawn by jp_pics.h), the top row and its More menu. Run by run.sh.
exec(open('tests/editor/sounds.py').read().split("with sync_playwright()")[0].replace('8123','8140'))
with sync_playwright() as p:
    b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox','--autoplay-policy=no-user-gesture-required']); c=b.new_context(viewport={'width':1280,'height':720},accept_downloads=True); c.add_init_script(FAKE); g=c.new_page(); errs=[]
    g.on('pageerror',lambda e:errs.append(str(e))); g.on('console',lambda m:errs.append(m.text) if m.type=='error' else None)
    U='http://127.0.0.1:8140/editor.html'; g.goto(U); g.wait_for_function('window.uranusEd'); w=lambda ms=80:g.wait_for_timeout(ms)
    I=lambda i:g.evaluate('i=>uranusEd.PAR.findIndex(p=>p.id===i)',i); T=lambda i,v:(g.evaluate('([i,v])=>uranusEd.turn(i,v)',[I(i),v]),w()); V=lambda i:g.evaluate('i=>uranusEd.S.v[i]',I(i))
    tabs=g.locator('[role=tab]'); names=tabs.evaluate_all('l=>l.map(t=>t.firstChild.textContent)'); tab=lambda n:(tabs.filter(has_text=n).first.click(),w())
    ck(names==['Sound source','Filter','Volume & keys','Movement','Effects','Rhythm','Everything'],'flikarna: %s'%names); ck(tabs.nth(0).get_attribute('aria-selected')=='true','första gången: Sound source')
    # the pictures: every section has one, inside its frame and with nothing but numbers in it
    r=g.evaluate('''()=>{const E=uranusEd,x=E.x,bad=[];let n=0;const at=(v)=>{E.PAR.forEach((p,i)=>x.jp_set(i,v===null?Math.floor(Math.random()*(p.max+1)):v?p.max:0))};
      for(let t=0;t<60;t++){at(t===0?0:t===1?1:null);for(const s of E.SECS){const a=x.jp_pic(s.pg)/4,f=new Float32Array(x.memory.buffer),m=f[a];let i=1,ops=0;if(!(m>5)){bad.push(s.title+" tom");continue}
        while(i<m){const k=f[a+i],q=(j)=>f[a+i+j];ops++;if(k===0){if(q(1)<0||q(2)<0||q(3)<1||q(4)<1||q(1)+q(3)>240||q(2)+q(4)>80)bad.push(s.title+" ruta "+[1,2,3,4].map(q));i+=6}else if(k===1){if(!(q(6)>0&&q(6)<41)||q(1)<0||q(2)<0)bad.push(s.title+" text");i+=7+q(6)}else if(k===2||k===3){const c=q(2);if(q(1)<0||q(1)+c>240)bad.push(s.title+" kurva");for(let j=0;j<c;j++)if(!Number.isFinite(q(6+j)))bad.push(s.title+" NaN");i+=6+c}else{bad.push(s.title+" okänt "+k);break}}
        if(i!==m)bad.push(s.title+" längd "+i+"/"+m);n+=ops}}return [n,[...new Set(bad)].slice(0,8)]}'''); ck(r[0]>1000 and not r[1],'bilderna: %d delar, inget utanför och inga konstiga tal %s'%tuple(r))
    g.select_option('#sound','48'); w()
    SHOWN='''()=>[...document.querySelectorAll('.sec')].filter(s=>s.offsetParent).map(s=>s.querySelector('h2').textContent)'''; seen=set(); fits=[]; low=[]
    for n in names[:-2]:
        tab(n); s=g.evaluate(SHOWN); seen|=set(s); m=g.evaluate('''()=>{const p=document.getElementById('panel').getBoundingClientRect(),h=document.querySelector('.hands').getBoundingClientRect(),k=document.getElementById('keys').getBoundingClientRect(),v=[...document.querySelectorAll('.sec')].filter(s=>s.offsetParent),o=v.filter(s=>s.scrollWidth>s.clientWidth+1).map(s=>s.textContent.slice(0,12)),
          pic=v.map(s=>{const q=s.querySelector('.pic svg');return q&&q.children.length>0&&q.getBoundingClientRect().width>200&&!/NaN|undefined/.test(q.innerHTML)});return [Math.round(p.bottom-h.top),k.bottom<=innerHeight+1,o,pic.every(Boolean),v.every(s=>s.querySelector('.say').textContent.length>9&&s.querySelector('.say').scrollWidth<=s.clientWidth),new Set(v.map(s=>Math.round(s.getBoundingClientRect().top))).size]}''')
        if m[0]>1 or not m[1] or m[2] or m[5]!=1: fits.append((n,m))
        if not (m[3] and m[4]): low.append((n,m))
        g.screenshot(path='build/editor/tab-%s.png'%n.split()[0].lower())
    ck(not fits,'varje flik och tangenterna ryms på 1280 x 720, i en rad %s'%fits); ck(not low,'varje grupp har en bild och en rad ord %s'%low)
    ck(seen==set(g.evaluate('uranusEd.SECS.map(s=>s.title)')),'alla grupper finns på någon flik'); tab('Volume'); ck(g.evaluate(SHOWN)==['ENV-2 (VCA)','VCA / KEYBOARD','KEY ASSIGN'],'Volume & keys: %s'%g.evaluate(SHOWN))
    tab('Filter'); ck(g.evaluate(SHOWN)==['VCF','VCF MODULATION','ENV-1','ENV-3'],'Filter: %s'%g.evaluate(SHOWN))
    # the picture follows: the knob, undo, another sound, the FM-1, and with the sound on
    P=lambda t='VCF':g.evaluate('t=>[...document.querySelectorAll(".sec")].find(s=>s.querySelector("h2").textContent===t).querySelector(".pic").innerHTML',t)
    a=P(); f=g.locator('[aria-label="VCF CUTOFF"]'); f.focus(); g.keyboard.press('PageUp'); w(); d=P(); ck(a!=d,'bilden följer reglaget'); g.click('#undo'); w(); ck(P()==a,'och ångra'); g.select_option('#sound','60'); w(); ck(P()!=a,'och ett annat ljud')
    g.select_option('#sound','48'); w(); g.keyboard.down('a'); g.wait_for_timeout(700); g.keyboard.up('a'); ck(g.evaluate('uranus.ctx.state')=='running' and P()==a,'(ljudet på)'); T('CUTOFF',20); ck(P()!=a,'också när ljudet är på'); g.click('#undo'); w(); ck(P()==a,'och ångra')
    e=P('ENV-1'); g.click('#midi'); w(200); g.evaluate('__in.onmidimessage({data:[0xB0,74,99]})'); w(); ck(P()!=a and P('ENV-1')==e,'vrids synten följer bilden, och bara den det gäller')
    # keys and memory
    tab('Movement'); g.keyboard.press('ArrowRight'); w(); ck(g.evaluate('document.activeElement.getAttribute("aria-selected")')=='true' and tabs.nth(4).get_attribute('aria-selected')=='true','pil höger: nästa flik'); g.keyboard.press('End'); w(); ck(tabs.nth(6).get_attribute('aria-selected')=='true','End: sista'); g.keyboard.press('Home'); g.keyboard.press('ArrowLeft'); w(); ck(tabs.nth(6).get_attribute('aria-selected')=='true','och runt'); ck(tabs.evaluate_all('l=>l.filter(t=>t.tabIndex===0).length')==1,'ett tabbstopp')
    ck(len(g.evaluate(SHOWN))==len(g.evaluate('uranusEd.SECS')) and g.locator('.ctl:visible').count()==g.evaluate('uranusEd.PAR.filter(p=>!p.hid).length') and not g.locator('.pic:visible').count(),'Everything: allt, en gång, som förut'); g.screenshot(path='build/editor/tab-all.png')
    tab('Effects'); g.reload(); g.wait_for_function('window.uranusEd'); w(); ck(tabs.nth(4).get_attribute('aria-selected')=='true' and 'CHORUS' in g.evaluate(SHOWN) and '<svg' in P('CHORUS'),'fliken är kvar efter omladdning, med bild')
    # the top row
    ck(g.evaluate('''()=>{const l=[...document.querySelectorAll('.deck > *')].filter(e=>e.offsetParent&&!e.classList.contains('sp')).map(e=>{const r=e.getBoundingClientRect();return r.top+r.height/2});return Math.max(...l)-Math.min(...l)<12}'''),'översta raden är en rad')
    M=['cmp','vary','blank','save','open','link']; vis=lambda:[i for i in M if g.locator('#'+i).is_visible()]; ck(not vis(),'More är stängd'); g.click('#more'); ck(vis()==M and g.get_attribute('#more','aria-expanded')=='true','More: alla sex'); g.screenshot(path='build/editor/more.png')
    g.keyboard.press('Escape'); ck(not vis() and g.evaluate('document.activeElement.id')=='more','Escape stänger'); g.click('#more'); g.locator('h1').click(); ck(not vis(),'klick utanför stänger'); g.click('#more'); g.click('#more'); ck(not vis(),'More igen stänger')
    g.select_option('#sound','48'); w(); v0=g.evaluate('uranusEd.S.v.join()'); g.click('#more'); g.click('#vary'); ck(not vis() and g.evaluate('uranusEd.S.v.join()')!=v0,'Vary ändrar och menyn stängs'); v1=g.evaluate('uranusEd.S.v.join()')
    g.click('#more'); g.click('#cmp'); ck(g.evaluate('uranusEd.S.v.join()')==v0 and g.get_attribute('#more','class')=='on' and 'as it was' in g.inner_text('#st'),'Compare: originalet, och More lyser'); 
    if not vis(): g.click('#more')
    g.click('#cmp'); ck(g.evaluate('uranusEd.S.v.join()')==v1 and g.get_attribute('#more','class')!='on','och tillbaka, släckt')
    # few buttons, each with a name of its own; what is seldom needed is under More, and the list of devices only when the FM-1 was not found
    q=c.new_page(); q.set_default_timeout(5000); q.goto(U); q.wait_for_function('window.uranusEd'); txt=lambda i:q.inner_text('#'+i); q.click('#more'); ck(not q.is_visible('#send') and q.is_visible('#save'),'inte ansluten: inget att skicka igen'); q.click('#more'); q.click('#lib'); lb=q.locator('#drawer .bar button:visible').all_inner_texts(); ck(lb==['Keep as new','Back up library','Back up FM-1','Restore from file','Get the 100 new sounds'],'Library: %s'%lb); q.click('#lib')
    q.locator('[role=tab]').filter(has_text='Rhythm').click(); ck(txt('dorig')=='Factory beat','Rhythm: %s'%txt('dorig'))
    q.click('#midi'); q.wait_for_timeout(200); ck(not q.is_visible('#port') and not q.is_visible('#midi') and not q.is_visible('#send') and q.is_visible('#listen'),'ansluten: bara valet av var det hörs'); n=q.evaluate('__sent.length'); q.click('#more'); ck(q.is_visible('#send'),'Send the sound again finns under More')
    if q.is_visible('#send'): z=q.evaluate("()=>{document.getElementById('send').click();return [__sent.length,document.getElementById('st').innerText]}"); ck(z[0]-n>=60 and not q.is_visible('#save') and 'Sent' in z[1],'och det skickas')      # (at once: what it says next comes after a moment)
    q.close()
    q=c.new_page(); q.add_init_script('{const o=navigator.requestMIDIAccess;navigator.requestMIDIAccess=async()=>{const a=await o();a.outputs.set("o2",{id:"o2",name:"Felucca",send(){}});return a}}'); q.goto(U); q.wait_for_function('window.uranusEd'); q.click('#midi'); q.wait_for_timeout(200); ck(q.is_visible('#port'),'två FM-1: listan syns, så att man kan välja'); q.close()
    # a small laptop's window: the pictures give way, not the knobs
    g.set_viewport_size({'width':1366,'height':650}); o=[]
    for n in names[:-2]: tab(n); m=g.evaluate('''()=>[Math.round(document.querySelector('.hands').getBoundingClientRect().top-document.getElementById('panel').getBoundingClientRect().bottom),Math.round(innerHeight-document.getElementById('keys').getBoundingClientRect().bottom),Math.min(...[...document.querySelectorAll('.pic')].filter(e=>e.offsetParent).map(e=>e.clientHeight))]'''); (m[0]>=-1 and m[1]>=-1 and m[2]>=80) or o.append((n,m))
    ck(not o,'1366 x 650: allt ryms %s'%o); g.screenshot(path='build/editor/low.png')
    # the library over a tab: all of it is over the keys, and there is room for a list
    for h in (720,900):
        g.set_viewport_size({'width':1280,'height':h}); g.click('#lib'); w(); m=g.evaluate('''()=>{const r=document.getElementById('rows').getBoundingClientRect(),d=document.getElementById('drawer').getBoundingClientRect(),k=document.querySelector('.hands').getBoundingClientRect();return [Math.round(k.top-d.bottom),Math.round(Math.min(r.bottom,k.top)-r.top)]}'''); ck(m[0]>=-1 and m[1]>=120,'%d: biblioteket slutar ovanför tangenterna, listan är %d hög (%d)'%(h,m[1],m[0])); g.screenshot(path='build/editor/tablib%d.png'%h); g.click('#lib')
    # small screens
    g.set_viewport_size({'width':390,'height':800})
    for n in names: tab(n); ck(g.evaluate('document.documentElement.scrollWidth<=innerWidth'),'390: %s utan sidledsrullning'%n); g.screenshot(path='build/editor/phone-%s.png'%n.split()[0].lower())
    ck(g.evaluate('(()=>{const t=document.querySelector("[aria-selected=true]").getBoundingClientRect();return t.left>=0&&t.right<=innerWidth})()'),'den valda fliken syns')
    for wd in (820,1024,1440,1920):
        g.set_viewport_size({'width':wd,'height':900})
        for n in names: tab(n); o=g.evaluate('document.documentElement.scrollWidth<=innerWidth&&[...document.querySelectorAll(".sec")].filter(s=>s.offsetParent).every(s=>s.scrollWidth<=s.clientWidth+1&&s.querySelector(".say").scrollWidth<=s.querySelector(".say").clientWidth)'); o or ck(False,'%d: %s får inte plats'%(wd,n))
        tab('Filter'); g.screenshot(path='build/editor/w%d.png'%wd)
    ck(not errs,'inga fel i konsolen %s'%errs[:3]); b.close()
print("KLART" if not bad else "FEL: %s"%bad)
