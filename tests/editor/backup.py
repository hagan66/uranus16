# The FM-1's own sounds in a file, and back. The FM-1 is fm1-dock's simulated one (docs/demo.js), which answers the bank commands
# as its dock.c does; the files are checked with fm1-dock's own tools/hbdeploy.py. In parts that can go at the same time:
#   backup.py (the file, back up, put back)    backup.py lost (what gets lost, or is pressed, on the way)    backup.py store (what 1.1 keeps beside the banks)    backup.py beats (the drum patterns and the sequence, from 1.2)    backup.py new (Get the 100 new sounds)    backup.py cut (the same, cut off; cut 1, 2 or 3: at that bank)
#   backup.py real DIR (what the page sends for Get the 100 new sounds to an FM-1 with the banks in DIR/banks.json, into DIR/sent.json: for tests/emulator/memory.mjs)
import datetime,functools,http.server,json,os,struct,sys,threading,zlib
from playwright.sync_api import sync_playwright
PART=(sys.argv[1:] or ['backup'])[0]; LOST=PART=='lost'; STORE=PART in ('store','cut'); CUT=PART=='cut' and [int(k) for k in sys.argv[2:]] or [1,2,3]; PORT=8126+[0,1,2,3,8,9][['backup','lost','store','beats','new','real'].index(PART)] if PART!='cut' else 8130+CUT[0]; T='build/editor/%s-'%(PART if PART=='real' else ''.join(sys.argv[1:] or ['backup']))      # (a port and files of its own)
DOCK=os.environ.get('FM1_DOCK','fm1-dock'); sys.path.insert(0,DOCK+'/tools'); import hbdeploy as hb
class H(http.server.SimpleHTTPRequestHandler):
    def translate_path(self,p): return DOCK+p[5:].split('?')[0] if p.startswith('/dock/') else super().translate_path(p)
    def log_message(self,*a): pass
srv=http.server.ThreadingHTTPServer(('127.0.0.1',PORT),functools.partial(H,directory='site')); threading.Thread(target=srv.serve_forever,daemon=True).start()
bad=[]
def ck(c,t): print(("ok   " if c else "FAIL ")+t); c or bad.append(t)
U='http://127.0.0.1:%d/editor.html'%PORT; NAME='URANUS 16'; os.makedirs('build/editor',exist_ok=True)
def put(p,b): open(T+p,'wb').write(b); return T+p
def hbk(*banks,name=NAME,version=1): return hb.hbk_pack([dict(name=name,idx=i,version=version,data=d) for i,d in banks])

with sync_playwright() as p:
    b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox']); errs=[]
    def page(**kw):
        c=b.new_context(viewport={'width':1440,'height':900},accept_downloads=True,**kw); g=c.new_page(); g.set_default_timeout(8000); g.on('pageerror',lambda e:errs.append(str(e))); return g
    g=page(); g.goto(U); g.wait_for_function('window.uranusEd')
    # ---- a bank as the synth stores it, from the firmware in the page: slots 1..128, 129..256
    g0=g; blank=g.evaluate('()=>{const x=uranusEd.x;return [...new Uint8Array(x.memory.buffer,x.jp_blank(),50)]}')
    lib=g.evaluate('''()=>{const x=uranusEd.x,o=[];for(let i=0;i<256;i++)o.push([...new Uint8Array(x.memory.buffer,x.jp_slot(i),50),...new Uint8Array(x.memory.buffer,x.jp_name(i),12)]);return o}''')
    MAGIC=0x4A50424F
    def bank(k,own={}):                             # own: {slot (from 1): (name, {value's place: value})}
        s=[bytes(v) for v in lib[k*128:k*128+128]]
        for no,(name,vals) in own.items():
            v=bytearray(s[no-1-k*128]); v[50:62]=name.encode().ljust(12,b'\0')
            for i,x in vals.items(): v[i]=x
            s[no-1-k*128]=bytes(v)
        return struct.pack('<I',MAGIC)+b''.join(s)
    A=bank(0,{110:('EGEN LEAD',{0:2}),111:('MIN BAS',{1:1})}); B=bank(1,{200:('LJUD 200',{3:9})})
    ck(len(A)==7940,'en bank är 7940 byte')
    # ---- the file
    J=lambda s,*a:g.evaluate(s,*a)
    js='''([banks])=>[...FM1Bank.pack(banks.map(([idx,d])=>({idx,version:1,data:Uint8Array.from(d)})))]'''
    ck(bytes(J(js,[[[0,list(A)],[1,list(B)]]]))==hbk((0,A),(1,B)),'filen är byte för byte som fm1-docks egen')
    un='''d=>{try{return FM1Bank.unpack(Uint8Array.from(d)).map(b=>[b.idx,b.version,[...b.data]])}catch(e){return e.message}}'''
    ck(J(un,list(hbk((0,A),(1,B))))==[[0,1,list(A)],[1,1,list(B)]],'och läses tillbaka lika')
    mix=hb.hbk_pack([dict(name='CS-1',idx=0,version=3,data=b'abc'),dict(name=NAME,idx=1,version=1,data=B)])
    ck(J(un,list(mix))==[[1,1,list(B)]],'andra syntars banker i samma fil hoppas över')
    f=bytearray(hbk((0,A))); f[500]^=1
    for t,d,w in (('trasig byte',f,'damaged'),('avklippt',hbk((0,A))[:4000],'damaged'),('avklippt huvud',hbk((0,A))[:30],'damaged'),('format 2',b'HBKF\2\0'+hbk((0,A))[6:],'newer'),
                  ('annan synt',hbk((0,A),name='CS-1'),'no URANUS 16'),('inte en backup',b'{"format":"uranus16-sound"}','not a backup'),('tom',b'','not a backup')):
        m=J(un,list(d)); ck(isinstance(m,str) and w in m,'%s avvisas: %s'%(t,m if isinstance(m,str) else 'NEJ'))
    kn=lambda d:J('d=>FM1Bank.known(Uint8Array.from(d))',list(d))
    ck(kn(A) and not kn(A[:-1]) and not kn(struct.pack('<I',MAGIC+1)+A[4:]) and not kn(b''),'en banks sort känns igen på märke och längd')

    # ---- an FM-1 at the page's MIDI. As in Chrome: every access has ports of its own, and only one that asked for SysEx may send or hear it
    FAKE="""(()=>{const sc=%s;window.asked=[];window.cmds=[];window.other=[];
    const dev=window.devP=sc?import('/dock/docs/demo.js').then(({Device})=>{const d=new Device(sc,0x2400,null,null),f=d.dock.bind(d);d.cur=Math.max(0,d.modules().findIndex(m=>m.name==='URANUS 16'));
      d.dock=r=>{if(r){cmds.push(r.cmd===0x26?'W'+String.fromCharCode(r.d[0]):r.cmd);if(window.onCmd&&onCmd(r,d)===false)return}f(r)};/* the real one leaves whatever was in its memory after a name's 0 (tests/emulator/backup.mjs found it) */
      const say=d.reply.bind(d);d.reply=(c,s,p,ms)=>{p=[...p];const at=p[1]===255?0:c===2?16:c===0x24?20:0;if(at)for(let k=p.indexOf(0,at)+1;k<at+24;k++)p[k]=0xC0+k;say(c,s,p,ms)};
      return window.dev=d}):Promise.resolve(null);
    navigator.requestMIDIAccess=async o=>{asked.push(!!(o&&o.sysex));if(window.deny&&o&&o.sysex)throw new DOMException('no',deny===1?'SecurityError':deny);const sx=!!(o&&o.sysex),d=await dev,a={inputs:new Map(),outputs:new Map(),onstatechange:null};
      a.outputs.set('p',{id:'p',name:'prologue SOUND',send:m=>other.push([...m])});
      if(d){const i={id:'i',name:'Felucca',onmidimessage:null};d.input.addEventListener('midimessage',e=>{if(i.onmidimessage&&(sx||e.data[0]!==0xF0))i.onmidimessage({data:e.data})});a.inputs.set('i',i);
        a.outputs.set('o',{id:'o',name:'Felucca',send:m=>{if(m[0]===0xF0&&!sx)throw new DOMException('no sysex','InvalidAccessError');d.output.send(m)}})}
      return a}})();"""
    ON=dict(model='FM-1',identity='FM-1_9161981',dock='1.0',package=[['SINE',0,0]],added=[[NAME,90000]],banks=[])
    def unit(scene,*banks):
        g=page(); g.add_init_script(FAKE%json.dumps(scene)); g.goto(U); g.wait_for_function('window.uranusEd'); g.evaluate('devP')
        for k,(i,d) in enumerate(banks): g.evaluate('([k,name,idx,d])=>{dev.banks[k]={name,idx,data:Uint8Array.from(d)}}',[k,NAME,i,list(d)])
        g.click('#lib'); return g
    on=lambda g:{x[0]:bytes(x[1]) for x in g.evaluate('dev.banks.filter(b=>b&&b.name==="URANUS 16").map(b=>[b.idx,[...b.data]])')}
    st=lambda g:g.inner_text('#fs'); wrote=lambda g:g.evaluate('cmds.some(c=>String(c)[0]==="W"||c===0x27)')
    def idle(g): g.wait_for_function('!document.getElementById("fbk").disabled',timeout=20000)
    def save(g,do):                                 # what do() makes the page save: (name, bytes)
        with g.expect_download(timeout=15000) as d: do()
        d.value.save_as(T+'got.hbk'); idle(g); return d.value.suggested_filename,open(T+'got.hbk','rb').read()
    def quiet(g,do):                                # do() saves no file
        got=[]; g.on('download',lambda d:got.append(d)); do(); g.wait_for_timeout(150); idle(g); g.wait_for_timeout(150); return not got
    today=datetime.date.today().isoformat()

    A2=bank(0,{110:('NYARE',{0:1}),112:('BARA HÄR'.replace('Ä','A'),{2:3})}); give=lambda g,f:g.set_input_files('#hbk',put('in.hbk',f)); rows=lambda g:g.locator('#fp li').all_inner_texts()
    cps=lambda g:g.locator('#fcp button'); go=lambda g:(g.click('#fgo'),g.wait_for_timeout(100),idle(g))
    def ck16(s):
        h=2166136261
        for x in s: h=(h^x)*16777619&0xffffffff
        return (h^h>>16)&0xffff or 1
    def store(n,recs): return struct.pack('<II',0x4A505831,n)+b''.join(struct.pack('<H',ck16(recs[i][0]))+bytes(recs[i][1]+[0,64,64,64,0,44,90,96]).ljust(29,b'\0') if i in recs else bytes(31) for i in range(256))
    def s62(bk,no): return bk[4+62*((no-1)%128):4+62*((no-1)%128)+62]
    SEE=lambda g,banks:g.evaluate('b=>uranusEd.slotsOf(b.map(([idx,d])=>({idx,data:Uint8Array.from(d)})))',[[i,list(d)] for i,d in banks.items()])
    neu=lambda g,banks,no:','.join(SEE(g,banks)[no-1]['neu'].split(',')[:2])
    rec=lambda bk,no,v:{no-1:(s62(bk,no),v)}
    WASM=__import__('base64').b64encode(open('build/editor/synth.wasm','rb').read()).decode(); RN='URANUS 16 RHYTHM'
    def beat(*banks,js=''):
        g=unit(ON,*banks); g.evaluate('''async w=>{const x=(await WebAssembly.instantiate(Uint8Array.from(atob(w),c=>c.charCodeAt(0)),{})).instance.exports;x.jp_init();window.fm=x;window.now=()=>Array.from({length:201},(_,i)=>x.jp_rh_at(i));window.set=b=>b.forEach((v,i)=>x.jp_rh(i,v));window.saved=now();window.asks=0;
          window.onCmd=(r,d)=>{if(window.eat&&eat(r,d))return false;if(r.cmd===0x26&&r.d[0]===0x45)setTimeout(()=>set(saved),0);if(r.cmd!==0x23)return;asks++;if(window.peek)peek(r);new Uint8Array(x.memory.buffer,x.t_buf(),512).set(r.d);const rc=x.t_data(r.d.length);d.reply(0x23,r.seq,[rc?11:0,rc&255,d.cur]);return false}}''',WASM); g.click('#lib'); g.locator('[role=tab]').filter(has_text='Rhythm').click(); return g
    lb=lambda g:g.click('#lib'); NOW=lambda g:g.evaluate('now()'); ED=lambda g:g.evaluate('[...Rhythm.pack(uranusEd.S.r)]'); say=lambda g:g.inner_text('#st')
    # ---- an FM-1 from before 1.2: the list of 1.0 and 1.1 (web/older-sounds.uranus16), three sounds of somebody's own in it, and one among 129 to 256
    PAR=[q['id'] for q in g0.evaluate('uranusEd.PAR')]; OLD=[(m['name'],[m['values'][k] for k in PAR]) for m in json.load(open('web/older-sounds.uranus16'))['sounds']]
    s0=[bytes(v[:50])+n.encode().ljust(12,b'\0') for n,v in OLD[:81]]+[bytes(blank)+(b'USER %d'%(i+1)).ljust(12,b'\0') for i in range(81,128)]
    mine=lambda n,i,x:bytes(x if k==i else v for k,v in enumerate(s0[40][:50]))+n.encode().ljust(12,b'\0')
    s0[9]=mine('MIN EGEN',3,2); s0[40]=mine(OLD[40][0],12,77); s0[89]=mine('EGEN NITTI',0,1); O0=struct.pack('<I',MAGIC)+b''.join(s0)
    O1=[bytes(blank)+(b'USER %d'%(i+1)).ljust(12,b'\0') for i in range(128,256)]; O1[71]=mine('LJUD 200',3,9); O1=struct.pack('<I',MAGIC)+b''.join(O1)
    if PART=='backup':
        # ---- back up
        g=unit(ON,(0,A),(1,B)); n,f=save(g,lambda:g.click('#fbk'))
        ck(f==hbk((0,A),(1,B)) and __import__('re').fullmatch('URANUS 16 backup %s \\d{6}\\.hbk'%today,n),'backup: %s, allt med'%n)
        ck('103 of the 256' in st(g) and n in st(g) and 'Check that it is in your downloads' in st(g),'och säger hur många ljud: '+st(g)); ck(not wrote(g),'synten blir bara läst'); ck(g.evaluate('asked.join()')=='true','bara nu frågas det om SysEx'); g.context.close()
        g=unit(ON); ck(quiet(g,lambda:g.click('#fbk')) and 'Nothing' in st(g),'inget sparat på synten: '+st(g)); g.context.close()
        g=unit(ON,(1,B)); n,f=save(g,lambda:g.click('#fbk')); ck(f==hbk((1,B)) and '186 of the 256' in st(g),'bara 129-256 sparade: '+st(g)); g.context.close()
        g=unit(None); ck(quiet(g,lambda:g.click('#fbk')) and 'No FM-1' in st(g) and not g.evaluate('other.length'),'ingen FM-1: '+st(g)); g.context.close()
        g=unit({**ON,'dock':None}); ck(quiet(g,lambda:g.click('#fbk')) and 'did not answer' in st(g),'annan firmware: '+st(g)); g.context.close()
        g=unit({**ON,'added':[['CS-1',50000]]}); ck(quiet(g,lambda:g.click('#fbk')) and 'not on this FM-1' in st(g),'en annan synt på den: '+st(g)); g.context.close()
        g=unit(ON,(0,A)); g.evaluate('deny=1'); ck(quiet(g,lambda:g.click('#fbk')) and 'Allow' in st(g),'nej i webbläsaren: '+st(g)); g.evaluate('deny="InvalidStateError"'); ck(quiet(g,lambda:g.click('#fbk')) and 'could not start MIDI' in st(g),'datorns MIDI går inte igång: '+st(g)); g.context.close()
        g=unit(ON,(0,A)); g.evaluate('()=>{window.onCmd=(r,d)=>{if(r.cmd===0x25&&!window.once){window.once=1;d.banks[0].data[300]^=1}}}'); ck(quiet(g,lambda:g.click('#fbk')) and 'changed while' in st(g),'SAVE under läsningen: '+st(g)); g.context.close()
        g=unit(ON,(0,A)); g.click('#midi'); g.wait_for_timeout(200); ck(g.evaluate('asked.join()')=='false','Connect the FM-1 frågar som förut'); n,f=save(g,lambda:g.click('#fbk')); ck(f==hbk((0,A)),'backup även när den är ansluten'); g.context.close()

        # ---- put back
        g=unit(ON,(0,A2),(1,B)); n,f=save(g,lambda:give(g,hbk((0,A))))
        ck(f==hbk((0,A2),(1,B)) and n.startswith('URANUS 16 before restore '+today),'först en fil med synten som den är: '+n)
        r=rows(g); ck([x.split()[0] for x in r]==['110','111','112'],'listan har just de platser som ändras: %s'%r); ck('NYARE' in r[0] and 'EGEN LEAD' in r[0] and 'empty' in r[1] and 'MIN BAS' in r[1] and 'empty' in r[2],'med vad som var och vad som blir')
        t=g.inner_text('#fp p'); ck('NYARE, BARA HAR' in t and n in t and 'check that it is in your downloads' in t and 'sequencer' in g.inner_text('#fw') and 'SAVE' in g.inner_text('#fw'),'och namnger det som försvinner: '+t); ck(not wrote(g),'inget skrivet än'); g.screenshot(path='build/editor/restore.png')
        g.click('#fno'); ck(not g.locator('#fp').is_visible() and not wrote(g) and on(g)=={0:A2,1:B},'Cancel: inget skrivet')
        save(g,lambda:give(g,hbk((0,A)))); ck(quiet(g,lambda:g.click('#fgo')) and on(g)=={0:A,1:B},'Restore: synten har filens ljud, 129-256 som förut'); ck('Restored' in st(g) and '3 slots' in st(g) and not g.locator('#fp').is_visible(),st(g)); ck(g.evaluate('cmds.filter(c=>c==="WE").length')==1 and not g.evaluate('cmds.includes(0x27)'),'bara den halvan skrevs, inget raderades')
        ck(quiet(g,lambda:give(g,hbk((0,A)))) and 'already' in st(g) and not g.locator('#fp').is_visible(),'samma en gång till: '+st(g)); g.context.close()
        g=unit(ON); ck(quiet(g,lambda:give(g,hbk((0,A),(1,B)))) and g.locator('#fp li').count()==3,'en synt där inget sparats: ingen säkerhetsfil behövs'); g.click('#fgo'); g.wait_for_timeout(100); idle(g); ck(on(g)=={0:A,1:B},'båda halvorna skrivna'); g.context.close()
        # the older banks, as the firmware reads them: 61 bytes a sound, from before DELAY
        old=struct.pack('<I',0x4A50424E)+b''.join(A[4+62*i:4+62*i+49]+A[4+62*i+50:4+62*i+62] for i in range(128)); g=unit(ON,(0,A2)); save(g,lambda:give(g,hbk((0,old)))); r=rows(g); ck(any('EGEN LEAD' in x for x in r),'en gammal bank visas rätt (%d rader)'%len(r)); g.click('#fgo'); g.wait_for_timeout(100); idle(g); ck(on(g)[0]==old,'och läggs tillbaka som den var'); g.context.close()
        # ---- what can go wrong
        g=unit(ON,(0,A2))
        f=bytearray(hbk((0,A))); f[900]^=4
        for t,d,w in (('trasig fil',bytes(f),'damaged'),('annan synts fil',hbk((0,A),name='CS-1'),'no URANUS 16'),('nyare bank',hbk((0,struct.pack('<I',MAGIC+1)+A[4:])),'newer'),('bank 7',hbk((7,A)),'newer'),('ljud på lagrets plats',hbk((2,A)),'newer'),('en okänd bank bredvid',hbk((0,A),(2,struct.pack('<I',0x4A505832)+bytes(7940))),'newer')):
            ck(quiet(g,lambda:give(g,d)) and w in st(g) and not g.locator('#fp').is_visible(),'%s: %s'%(t,st(g)))
        ck(not wrote(g),'inget av det skrevs')
        save(g,lambda:give(g,hbk((0,A)))); A3=bank(0,{110:('NYARE',{0:1}),113:('SPARAT NYSS',{2:3})}); g.evaluate('d=>{dev.banks[0].data=Uint8Array.from(d)}',list(A3))
        n,f=save(g,lambda:g.click('#fgo')); ck(not wrote(g) and f==hbk((0,A3)) and any('SPARAT NYSS' in x for x in rows(g)) and g.locator('#fp').is_visible(),'SAVE på synten medan listan visas: ny lista, ny fil, inget skrivet')
        g.evaluate('()=>{window.nD=0;window.onCmd=(r,d)=>{if(r.cmd===0x26&&r.d[0]===0x44&&++nD>12){d.dockOn=false;return false}}}'); g.click('#fgo'); g.wait_for_timeout(100); idle(g)
        ck(on(g)=={0:A3} and 'did not answer' in st(g) and n in st(g),'kabeln ur mitt i: '+st(g)); g.evaluate('()=>{window.onCmd=null;dev.dockOn=true}'); g.click('#fgo'); g.wait_for_timeout(100); idle(g); ck(on(g)=={0:A} and 'Restored' in st(g),'ett försök till går bra')
        g.evaluate('d=>{dev.banks[0].data=Uint8Array.from(d)}',list(A2)); save(g,lambda:give(g,hbk((0,A)))); g.evaluate('()=>{window.onCmd=(r,d)=>{if(r.cmd===0x26&&r.d[0]===0x45)setTimeout(()=>{d.banks[0].data[700]^=1},60)}}'); g.click('#fgo'); g.wait_for_timeout(100); idle(g); ck('not come out right' in st(g) or 'changed while' in st(g),'fel i minnet efter skrivningen upptäcks: '+st(g)); g.context.close()
        # ---- everything needed is in sight, on a small laptop too, and not under the keyboard
        top='id=>{const e=document.getElementById(id),r=e.getBoundingClientRect(),h=document.elementFromPoint(r.x+r.width/2,r.y+r.height/2);return h===e}'
        g=unit(ON,(0,A2)); g.set_viewport_size({'width':1280,'height':720}); ck(all(g.evaluate(top,i) for i in('fbk','frs')),'knapparna syns direkt när Library öppnas')
        save(g,lambda:give(g,hbk((0,bytes(A[:4])+A[4+62:]+A[4:4+62])))); ck(g.locator('#fp li').count()>80 and all(g.evaluate(top,i) for i in('fgo','fno')),'Restore och Cancel syns, även med %d platser i listan'%g.locator('#fp li').count()); g.screenshot(path='build/editor/restore-l.png')
        many=bank(0,{n:('EGET %d'%n,{3:n}) for n in range(1,129)}); g.evaluate('d=>{dev.banks[0].data=Uint8Array.from(d)}',list(many)); g.click('#fno'); save(g,lambda:g.set_input_files('#file',put('in.hbk',hbk((0,A)))))
        ck('and 122 more' in g.inner_text('#fp p') and all(g.evaluate(top,i) for i in('fgo','fno')) and any('EGET 128' in x for x in rows(g)),'128 egna ljud försvinner (filen öppnad med Open file): knapparna syns ändå, alla står i listan')
        g.click('#fno'); ck(g.locator('#rows').is_visible() and g.locator('#find').is_visible(),'biblioteket är tillbaka efter Cancel'); g.context.close()
        g=unit(ON,(0,A2)); g.set_viewport_size({'width':390,'height':800}); save(g,lambda:give(g,hbk((0,A)))); ck(g.evaluate('document.documentElement.scrollWidth<=innerWidth') and g.locator('#fgo').is_visible(),'mobil utan sidledsrullning'); g.screenshot(path='build/editor/restore-m.png'); g.context.close()
    if LOST:
        # ---- the file from before a restore may never have been made (Cancel in the save dialog, downloads blocked): a copy stays in the browser
        g=unit(ON,(0,A2),(1,B)); ck(not g.locator('#fcp').is_visible(),'ingen kopia att visa från början'); save(g,lambda:give(g,hbk((0,A)))); g.click('#fno'); ck(cps(g).count()==0,'Cancel: ingen kopia'); save(g,lambda:give(g,hbk((0,A)))); go(g); ck(on(g)=={0:A,1:B} and cps(g).count()==1 and g.locator('#fcp').is_visible(),'efter Restore finns kopian i webbläsaren')
        g.reload(); g.wait_for_function('window.uranusEd'); g.evaluate('devP'); g.click('#lib'); n,f=save(g,lambda:cps(g).first.click()); ck(f==hbk((0,A2),(1,B)) and n.startswith('URANUS 16 before restore'),'även när sidan laddats om, och den är hel: '+n); g.context.close()
        g=unit(ON,(0,A2)); g.evaluate('()=>{const s=Storage.prototype.setItem;Storage.prototype.setItem=function(k,v){if(k.includes("before"))throw new DOMException("full","QuotaExceededError");s.call(this,k,v)}}'); asked=[]; g.on('dialog',lambda d:(asked.append(d.message),d.accept() if len(asked)>1 else d.dismiss()))
        save(g,lambda:give(g,hbk((0,A)))); go(g); ck(len(asked)==1 and 'before restore' in asked[0] and not wrote(g),'webbläsaren kan inte behålla en kopia: frågar om filen finns, nej: inget skrivet'); go(g); ck(len(asked)==2 and on(g)=={0:A},'ja: skrivet'); g.context.close()
        # ---- SAVE on the synth while it is being written: never overwritten
        late=bank(0,{110:('NYARE',{0:1}),112:('BARA HAR',{2:3}),113:('SPARAT NYSS',{2:3})}); lateB=bank(1,{200:('SENT',{1:2})})
        for t,js,w in (('mitt i','()=>{window.nD=0;window.onCmd=(r,d)=>{if(r.cmd===0x26&&r.d[0]===0x44&&++nD===10)d.banks[0].data=Uint8Array.from(LATE)}}',{0:late,1:B}),
                       ('när ordern att skriva tappats','()=>{window.onCmd=(r,d)=>{if(r.cmd===0x26&&r.d[0]===0x45&&!window.once){window.once=1;d.banks[0].data=Uint8Array.from(LATE);return false}}}',{0:late,1:B}),
                       ('i andra halvan medan första skrivs','()=>{window.onCmd=(r,d)=>{if(r.cmd===0x26&&r.d[0]===0x45&&!window.once){window.once=1;d.banks[1].data=Uint8Array.from(LATEB)}}}',{0:A,1:lateB})):
            g=unit(ON,(0,A2),(1,B)); g.evaluate('([a,b])=>{window.LATE=a;window.LATEB=b}',[list(late),list(lateB)]); B2=bank(1,{200:('FRAN FILEN',{1:9})}); save(g,lambda:give(g,hbk((0,A),(1,B2)))); g.evaluate(js); n,f=save(g,lambda:g.click('#fgo'))
            ck(on(g)==w and f==hbk(*w.items()) and g.locator('#fp').is_visible() and 'was saved on the FM-1' in g.inner_text('#fp p'),'SAVE %s: inte överskrivet, ny fil och ny lista'%t); go(g); ck(on(g)=={0:A,1:B2} and cps(g).count()==2,'och ett nytt ja skriver resten, båda kopiorna finns kvar'); g.context.close()
        # ---- leaving the page in the middle of writing is asked about, otherwise not
        g=unit(ON,(0,A2)); save(g,lambda:give(g,hbk((0,A)))); g.evaluate('()=>{window.lv=()=>{const e=new Event("beforeunload",{cancelable:true});dispatchEvent(e);return e.defaultPrevented};window.onCmd=r=>{if(r.cmd===0x26&&r.d[0]===0x44)window.mid=lv()}}'); before=g.evaluate('lv()'); go(g); ck(not before and g.evaluate('mid') and not g.evaluate('lv()'),'varnar om sidan lämnas medan det skrivs'); g.context.close()
        # ---- connected: the synth starts again after the write and tells which sound it has. That is not somebody choosing one
        g=unit(ON,(0,A2)); g.click('#midi'); g.wait_for_timeout(200); g.fill('#name','OSPARAT'); g.press('#name','Enter'); save(g,lambda:give(g,hbk((0,A))))
        g.evaluate("""()=>{const say=(...m)=>dev.input.dispatchEvent(Object.assign(new Event('midimessage'),{data:Uint8Array.from(m)}));window.beats=0;const rx=dev.rx.bind(dev);let w=0;dev.rx=d=>{if(d[0]===0xB0&&d[1]===119&&d[2]===3&&w)beats++;rx(d)};
          window.onCmd=r=>{if(r.cmd!==0x26)return;w=1;if(r.d[0]===0x45){say(0xB0,119,2);for(let i=0;i<50;i++)say(0xB0,14,i);say(0xB0,119,0);for(const c of 'NEG SYNC')say(0xB0,119,c.charCodeAt(0));say(0xB0,119,1)}}}""")
        go(g); ck(g.input_value('#name')=='OSPARAT','ett osparat ljud i editorn är kvar efter Restore, fast synten startat om'); g.context.close()
        # ---- messages that get lost. fm1-dock loses about one in a hundred that come to it (platform_poll: one that comes between its own look and the updater's), and says nothing
        def lossy(js,*banks): g=unit(ON,*banks); g.evaluate('()=>{window.nr=0;const say=dev.reply.bind(dev);window.eatReply=()=>false;dev.reply=(c,s,p,ms)=>{if(!eatReply(c,p))say(c,s,p,ms)};%s}'%js); return g
        g=lossy('window.onCmd=(r,d)=>++nr%9!==0',(0,A2),(1,B)); n,f=save(g,lambda:g.click('#fbk')); ck(f==hbk((0,A2),(1,B)),'var nionde fråga tappas: backupen blir hel ändå'); g.context.close()
        g=lossy('window.eatReply=(c,p)=>c===0x24&&p[1]===1&&!window.once&&(window.once=1)',(0,A),(1,B)); n,f=save(g,lambda:g.click('#fbk')); ck(f==hbk((0,A),(1,B)) and '103 of the 256' in st(g),'svaret om 129-256 tappas: ingen halv backup'); g.context.close()
        g=lossy('window.eatReply=(c,p)=>c===0x24&&p[1]===1',(0,A),(1,B)); ck(quiet(g,lambda:g.click('#fbk')) and 'did not answer' in st(g),'tappas det varje gång blir det ingen fil: '+st(g)); g.context.close()
        g=lossy('window.eatReply=(c,p)=>c===2&&p[1]!==255&&!window.once&&(p[16]===85)&&(window.once=1)',(0,A)); n,f=save(g,lambda:g.click('#fbk')); ck(f==hbk((0,A)),'svaret om vilken synt som är på den tappas: frågar igen'); g.context.close()
        g=lossy('dev.reply=((f)=>(c,s,p,ms)=>{f(c,s,p,ms);f(c,s,p,(ms||0)+3);f(c,(s+127)&127,[...p].map(x=>x^1),ms)})(dev.reply)',(0,A2),(1,B)); n,f=save(g,lambda:give(g,hbk((0,A)))); go(g); ck(f==hbk((0,A2),(1,B)) and on(g)=={0:A,1:B} and 'Restored' in st(g),'varje svar dubbelt, och ett gammalt emellan: rätt ändå'); g.context.close()
        for t,js in (('ordern att skriva','window.onCmd=(r,d)=>!(r.cmd===0x26&&r.d[0]===0x45&&++nr===1)'),('svaret på den','window.eatReply=(c,p)=>c===0x26&&p[1]===0x45&&++nr===1')):
            g=lossy(js,(0,A2)); save(g,lambda:give(g,hbk((0,A)))); g.click('#fgo'); g.wait_for_timeout(100); idle(g); ck(on(g)=={0:A} and 'Restored' in st(g),'%s tappas: %s'%(t,st(g))); g.context.close()
        g=unit(ON,(0,A2)); g.click('#midi'); g.wait_for_timeout(200); g.evaluate('()=>{window.ccs=0;const rx=dev.rx.bind(dev);dev.rx=d=>{if(d[0]===0xB0&&d[1]!==119)ccs++;rx(d)}}'); save(g,lambda:give(g,hbk((0,A)))); g.click('#fgo'); g.wait_for_timeout(100); idle(g); g.wait_for_timeout(100); ck(on(g)[0]==A and g.evaluate('ccs')>=50 and not g.evaluate('other.length'),'ansluten: ljudet i editorn skickas igen efteråt, synten bredvid får inget'); g.context.close()
    if PART=='real':
        g=beat(*json.load(open(sys.argv[2]+'/banks.json'))); g.evaluate('()=>{const s=dev.output.send.bind(dev.output);window.sent=[];dev.output.send=m=>{if(m[0]===0xF0)sent.push([...m]);s(m)}}')
        lb(g); save(g,lambda:g.click('#fls')); print('     '+g.inner_text('#fp p')); go(g); ck('The 100 new sounds are on' in st(g),st(g)); json.dump(g.evaluate('sent'),open(sys.argv[2]+'/sent.json','w')); g.context.close()
    if PART=='new':
        # ---- Get the 100 new sounds: an FM-1 that keeps the older list, since sounds were saved there. Every sound of somebody's own is there afterwards too
        OX=store(7,rec(O0,10,[66,2])|rec(O1,200,[55,1])); NEW100=SEE(g0,{})[:100]; WAS={0:O0,1:O1,2:OX}; get=lambda g:g.click('#fls'); txt=lambda g:g.inner_text('#fp p')
        def same(g,t):
            z=SEE(g,on(g)); w=SEE(g,WAS); ck(z[:100]==NEW100 and z[100]==w[9] and z[101]==w[40] and z[102]==w[89] and z[199]==w[199] and w[9]['neu'].startswith('66,2') and w[199]['neu'].startswith('55,1') and sum(not s['empty'] for s in z)==104,t)
        g=beat(*WAS.items()); g.evaluate('()=>{const b=now();b[2]=0x55;b[160]=62;set(b)}'); r0=NOW(g); lb(g); n,f=save(g,lambda:get(g)); u=hb.hbk_unpack(f); ck({x['idx']:bytes(x['data']) for x in u if x['name']==NAME}==WAS and bytes(u[-1]['data'])==bytes(r0) and n in txt(g),'först en fil med allt som det är: '+txt(g)); ck('(4) stay' in txt(g) and '3 of them move' in txt(g) and not wrote(g) and g.inner_text('#fgo')=='Put them there' and g.locator('#fp li').count()>=100,'inget skrivet än, och det står vad som händer'); g.screenshot(path='build/editor/new.png')
        go(g); same(g,'de 100 nya på 1-100, de egna efter dem, 200 där det var'); ck(NOW(g)==r0 and 'The 100 new sounds are on' in st(g) and not g.evaluate('cmds.includes(0x27)'),'takterna kvar: '+st(g)); ck(quiet(g,lambda:get(g)) and 'already' in st(g),'en gång till: '+st(g))
        save(g,lambda:give(g,f)); ck(g.inner_text('#fgo')=='Restore','(knappen heter Restore igen)'); go(g); o=on(g); ck(o[0]==O0 and o[1]==O1 and SEE(g,o)==SEE(g,WAS) and NOW(g)==r0,'och filen ger tillbaka allt precis som det var: '+st(g)); g.context.close()
        # cut off after each of the three that are written, and tried again: nothing twice, nothing gone
        for k in (1,2):
            g=beat(*WAS.items()); lb(g); save(g,lambda:get(g)); g.evaluate('k=>{let n=0;window.eat=r=>{if(r.cmd===0x26&&r.d[0]===0x45)n++;return n>=k&&!(n===k&&r.d[0]===0x45)}}',k); go(g); z=SEE(g,on(g)); ck('100 new' not in st(g) and all(any(s['name']==n for s in z) for n in ('MIN EGEN','EGEN NITTI','LJUD 200')),'(avbrutet efter %d: %s)'%(k,st(g)))
            g.evaluate('eat=null'); (save(g,lambda:g.click('#fgo')) if k==1 else None); go(g); same(g,'och ett försök till: allt rätt: '+st(g)); g.context.close()
        # (after the second all is there: 129 to 256 are the same). So many of somebody's own that they go on past 128: that half first, and a cut between them loses none
        M0=struct.pack('<I',MAGIC)+b''.join(mine('E%d'%i,1,2) if i<40 else s0[i] for i in range(128)); g=beat((0,M0),(1,O1)); lb(g); save(g,lambda:get(g)); g.evaluate('()=>{let n=0;window.eat=r=>{if(r.cmd===0x26&&r.d[0]===0x45)n++;return n>=1&&r.d[0]!==0x45}}'); go(g)
        has=lambda z:[sum(s['name']==n for s in z) for n in ['E%d'%i for i in range(40)]+[OLD[40][0],'EGEN NITTI','LJUD 200']]; o=on(g); z=SEE(g,o); ck(o[0]==M0 and o[1]!=O1 and min(has(z))>=1,'(avbrutet mellan halvorna: %s)'%st(g)); g.evaluate('eat=null'); save(g,lambda:g.click('#fgo')); go(g); z=SEE(g,on(g)); ck(z[:100]==NEW100 and has(z)==[1]*43 and [z[i]['name'] for i in (100,139,140,141)]==['E0','E39',OLD[40][0],'EGEN NITTI'],'och ett försök till: var och en en gång: '+st(g)); g.context.close()
        # saved on it meanwhile: a new list, with that sound too
        g=beat(*WAS.items()); lb(g); save(g,lambda:get(g)); l=bytearray(O0); l[4+62*95:4+62*96]=mine('NYSS',1,2); g.evaluate('d=>{dev.banks[0].data=Uint8Array.from(d)}',list(l)); save(g,lambda:g.click('#fgo')); ck(not wrote(g) and '(5) stay' in txt(g),'SAVE medan listan visas: ny lista: '+txt(g)); go(g); z=SEE(g,on(g)); ck([z[i]['name'] for i in (100,101,102,103)]==['MIN EGEN',OLD[40][0],'EGEN NITTI','NYSS'],'med det ljudet också'); g.context.close()
        # where it can't be, or need not
        g=beat(); lb(g); ck(quiet(g,lambda:get(g)) and 'already' in st(g) and not wrote(g),'inget sparat: '+st(g)); g.context.close()
        g=beat((0,A),(1,B)); lb(g); ck(quiet(g,lambda:get(g)) and 'already' in st(g) and not wrote(g),'den nya listan redan: '+st(g)); g.context.close()
        full=lambda k:struct.pack('<I',MAGIC)+b''.join(mine('E%d'%(k+i),1,2) if i or k else s0[0] for i in range(128)); g=beat((0,full(0)),(1,full(128))); lb(g); ck(quiet(g,lambda:get(g)) and 'no room' in st(g) and not wrote(g),'255 egna: '+st(g)); g.context.close()
        g=unit(ON,(0,O0)); ck(quiet(g,lambda:get(g)) and '1.2' in st(g) and not wrote(g),'1.1 på synten: '+st(g)); g.context.close()
        # a browser with sounds from before 1.2 keeps the older list, and a sound kept from another list is not taken for the one that has its slot now
        import base64
        g=page(); g.add_init_script('localStorage["uranus16.1"]=%s'%json.dumps(base64.b64encode(O0).decode())); g.goto(U); g.wait_for_function('window.uranusEd'); ck(g.locator('#sound option').first.inner_text().split('  ')[1]==OLD[0][0] and g.evaluate('uranusEd.S.slot')==48,'webbläsaren har sparade ljud: den äldre listan där'); g.context.close()
        g=page(); e=dict(v=OLD[48][1],o=OLD[48][1],name=OLD[48][0],slot=48,lib=None); g.add_init_script('localStorage["uranus16.edit"]=%s'%json.dumps(json.dumps(e))); g.goto(U); g.wait_for_function('window.uranusEd'); ck(g.evaluate('uranusEd.S.slot')==-1 and g.input_value('#name')==OLD[48][0],'förra ljudet tillbaka, men inte som plats 49'); g.context.close()
    if PART=='beats':
        # ---- the drum patterns, the sequence and the kit. Behind the simulated device's MODULE message (0x23) is the firmware itself; after a bank is written it starts again, with what it had stored
        def do(g,b): g.click(b); g.wait_for_timeout(60); g.wait_for_function('!document.getElementById("dsend").disabled',timeout=20000)
        g=beat((0,A)); base=NOW(g); ck(g.evaluate('asks')==0 and not g.locator('#dback').is_visible(),'inget frågas eller skickas av sig självt')
        g.click('#pats button:nth-child(3)'); g.click('#dnew'); g.click('#snew'); e=ED(g); ck(NOW(g)==base,'nytt i editorn: synten är som den var'); do(g,'#dsend'); n=NOW(g); ck(n[36:54]==e[36:54]!=base[36:54] and n[:36]+n[54:]==base[:36]+base[54:] and g.evaluate('fm.t_pattern()')==2 and 'Pattern 3' in say(g),'Send: bara mönster 3, och det är valt på synten: '+say(g)); ck(g.evaluate('asks')<20 and not wrote(g),'en synt med de vanliga takterna läses fort, och inga ljud rörs')
        do(g,'#dsend'); ck('already' in say(g),'en gång till: '+say(g)); ck('KIT' not in say(g),'(samma kit)'); g.click('#kit button:text-is("HARD")'); do(g,'#dsend'); ck('KIT is SOFT there' in say(g) and NOW(g)[177]==base[177],'HARD här och SOFT där, inte ansluten: det sägs, och inget ändras: '+say(g)); g.click('#kit button:text-is("SOFT")'); do(g,'#dback'); ck(NOW(g)==base and not g.locator('#dback').is_visible() and ED(g)==e,'Put back: '+say(g))
        do(g,'#ssend'); n=NOW(g); ck(n[144:177]==e[144:177] and n[:144]+n[177:]==base[:144]+base[177:],'Send för slingan: bara den: '+say(g)); do(g,'#dsend'); do(g,'#sback'); n=NOW(g); ck(n[144:177]==base[144:177] and n[36:54]==e[36:54] and g.locator('#dback').is_visible(),'de läggs tillbaka var för sig')
        own=g.evaluate('()=>{const b=now();b[5]=0x81;b[100]=7;b[144]=6;b[146]=254;b[150]=61;b[165]=40;b[180]=99;set(b);return b}'); do(g,'#rget'); ck(ED(g)==own and g.evaluate('uranusEd.S.g.made')==False,'Get: allt som synten har, trumljuden också: '+say(g)); g.click('#undo'); ck(ED(g)==e,'och ångra ger tillbaka mina'); g.context.close()
        # what can go wrong
        g=beat((0,A)); g.evaluate('()=>{window.nr=0;window.eat=r=>++nr%9===0;const b=now();b[7]=3;set(b)}'); g.click('#dnew'); do(g,'#dsend'); ck(NOW(g)[:18]==ED(g)[:18] and NOW(g)[7]==ED(g)[7],'var nionde fråga tappas: framme ändå: '+say(g)); g.context.close()
        g=beat((0,A)); g.evaluate('()=>{const b=now();b[7]=3;set(b);window.peek=r=>{if(asks===40)fm.jp_rh(6,9);if(asks===41)fm.jp_rh(200,9)}}'); do(g,'#rget'); n=NOW(g); ck(n[6]==9 and n[200]==9 and ED(g)==n,'ett steg ändras på synten medan den läses: läser om'); g.context.close()
        g=beat((0,A)); g.evaluate('fm.t_rec(1)'); g.click('#snew'); do(g,'#ssend'); ck(NOW(g)==base and 'recording' in say(g) and not g.locator('#sback').is_visible(),'synten spelar in: '+say(g)); g.context.close()
        g=beat((0,A)); g.evaluate('()=>{window.eat=r=>r.cmd===0x23&&r.d[0]===0x77}'); g.click('#snew'); do(g,'#ssend'); ck(NOW(g)==base and 'did not answer' in say(g) and g.locator('#sback').is_visible(),'inget svar: '+say(g)); g.evaluate('eat=null'); do(g,'#sback'); ck(NOW(g)==base and 'as it was' in say(g),'det som var går att lägga tillbaka, om det ändå kom fram')
        do(g,'#ssend'); g.reload(); g.wait_for_function('window.uranusEd'); ck(g.locator('#sback').is_hidden() is False or g.locator('[role=tab][aria-selected=true]').inner_text().startswith('Rhythm') and g.locator('#sback').is_visible(),'Put back finns kvar när sidan laddats om'); g.context.close()
        g=beat((0,A)); g.evaluate('dev.cur=0'); do(g,'#dsend'); ck('Another synth' in say(g) and g.evaluate('asks')==0,'en annan synt är vald: den får inget: '+say(g)); lb(g); n,f=save(g,lambda:g.click('#fbk')); ck(f==hbk((0,A)) and 'are not in it' in st(g),'och backupen säger att takterna inte är med: '+st(g)); g.context.close()
        g=unit(ON,(0,A)); g.click('#lib'); g.locator('[role=tab]').filter(has_text='Rhythm').click(); g.click('#dnew'); do(g,'#dsend'); ck('1.2' in say(g),'1.1 på synten: '+say(g)); e=ED(g); do(g,'#rget'); ck('1.2' in say(g) and ED(g)==e,'Get också: '+say(g)); g.evaluate('deny=1'); do(g,'#dsend'); ck('Allow' in say(g),'nej i webbläsaren: '+say(g)); g.context.close()
        g=unit(None); g.click('#lib'); g.locator('[role=tab]').filter(has_text='Rhythm').click(); do(g,'#ssend'); ck('No FM-1' in say(g) and not g.evaluate('other.length'),'ingen FM-1: '+say(g)); g.context.close()
        # ---- Put back when the FM-1 has something else by now than what was sent
        asks=[]; 
        def ans(g,yes): g.once('dialog',lambda d:(asks.append(d.message),d.accept() if yes else d.dismiss()))
        g=beat((0,A)); g.click('#dnew'); do(g,'#dsend'); g.evaluate('()=>{const b=now();b[2]=0x77;b[12]=0x3c;set(b)}'); own=NOW(g); ans(g,False); do(g,'#dback'); ck(NOW(g)==own and len(asks)==1 and 'Nothing was changed' in say(g) and g.locator('#dback').is_visible(),'ändrat på synten efter Send: Put back frågar först: %s'%asks)
        ans(g,True); do(g,'#dback'); ck(NOW(g)==base and len(asks)==2 and g.locator('#dback').is_visible(),'ja: tillbaka: '+say(g)); do(g,'#dback'); ck(NOW(g)==own and len(asks)==2,'och det som fanns där emellan går att få igen'); g.context.close()
        # what is kept for Put back: in a browser that is full, and with the page in two tabs
        g=beat((0,A)); g.evaluate("()=>{const s=Storage.prototype.setItem;Storage.prototype.setItem=function(k,v){if(window.full)throw new DOMException('full','QuotaExceededError');return s.call(this,k,v)};window.full=1}"); g.click('#dnew'); do(g,'#dsend'); ck('until' in say(g) and g.locator('#dback').is_visible(),'webbläsaren är full: '+say(g)); do(g,'#dback'); ck(NOW(g)==base,'men så länge sidan är öppen går det'); g.context.close()
        g=beat((0,A)); g.evaluate('p=>localStorage.setItem("uranus16.had",JSON.stringify({1:[p,Array(18).fill(1)]}))',base[18:36]); g.click('#dnew'); do(g,'#dsend'); ck(g.evaluate('Object.keys(JSON.parse(localStorage["uranus16.had"])).join()')=='0,1','det en annan flik har sparat är kvar'); do(g,'#dback'); ck(g.evaluate('Object.keys(JSON.parse(localStorage["uranus16.had"])).join()')=='1','och bara det egna tas bort'); g.click('#pats button:nth-child(2)'); ck(g.locator('#dback').is_visible(),'dess Put back syns här också'); g.context.close()
        # the sounds are backed up although the rhythm can't be read
        g=beat((0,A)); g.evaluate('()=>{let i=0;setInterval(()=>fm.jp_rh(2,i++&255),20)}'); lb(g); n,f=save(g,lambda:g.click('#fbk')); ck(f==hbk((0,A)) and 'not in it' in st(g) and 'changed' in st(g),'stegen ändras hela tiden: ljuden sparas ändå: '+st(g)); g.context.close()
        g=beat((0,A)); g.evaluate('()=>{window.eat=r=>r.cmd===0x23}'); lb(g); n,f=save(g,lambda:g.click('#fbk')); ck(f==hbk((0,A)) and 'not in it' in st(g),'inget svar om takterna: '+st(g)); g.context.close()
        # a restore that stops after a bank: the synth has started again with older patterns. The next try puts back those that were there
        SET=list(base); SET[2]=0x55; SET[160]=62; g=beat((0,A2)); g.evaluate('b=>set(b)',SET); lb(g); save(g,lambda:give(g,hbk((0,A)))); g.evaluate('()=>{let w=0;window.eat=r=>{if(r.cmd===0x26&&r.d[0]===0x45)w=1;return w&&r.cmd===0x23}}'); go(g); ck(on(g)=={0:A} and NOW(g)!=SET and 'did not answer' in st(g),'(avbrutet efter banken: %s)'%st(g))
        g.evaluate('eat=null'); n,f=save(g,lambda:g.click('#fgo')) if g.locator('#fgo').is_visible() else save(g,lambda:give(g,hbk((0,A)))); ck(any('rum patterns' in x and 'before' in x for x in rows(g)),'andra försöket: takterna står i listan: %s'%rows(g)); go(g); ck(NOW(g)==SET and on(g)=={0:A} and 'Restored' in st(g),'och är som före det första: '+st(g)); ck(quiet(g,lambda:give(g,hbk((0,A)))) and 'already' in st(g),'sedan är allt klart'); g.context.close()
        # ---- in the backup
        def file(rh,*banks,ver=1): return hb.hbk_pack([dict(name=NAME,idx=i,version=ver,data=d) for i,d in banks]+([dict(name=RN,idx=0,version=ver,data=bytes(rh))] if rh else []))
        MY=list(base); MY[2]=0x55; MY[160]=62; OLD=list(base); OLD[20]=0xF0
        g=beat((0,A),(1,B)); g.evaluate('b=>set(b)',MY); lb(g); n,f=save(g,lambda:g.click('#fbk')); ck(f==file(MY,(0,A),(1,B)) and 'drum patterns' in st(g),'takterna och slingan är med i backupen: '+st(g)); u=hb.hbk_unpack(f); ck(len(u)==3 and u[2]['name']==RN and bytes(u[2]['data'])==bytes(MY),'fm1-docks eget verktyg läser filen')
        ck(quiet(g,lambda:give(g,f)) and 'already' in st(g),'samma fil tillbaka: '+st(g))
        g.evaluate('b=>set(b)',OLD); n,s=save(g,lambda:give(g,f)); ck(s==file(OLD,(0,A),(1,B)) and g.locator('#fp li').count()==1 and 'rum patterns' in rows(g)[0],'bara takterna skiljer: %s %s'%(rows(g),g.inner_text('#fp p'))); ck(NOW(g)==OLD,'inget skrivet än'); go(g); ck(NOW(g)==MY and not wrote(g) and 'Restored' in st(g),'Restore: tillbaka, utan att ljuden skrivs om: '+st(g)); g.context.close()
        g=beat((0,A2)); g.evaluate('b=>{set(b);saved=now()}',OLD); lb(g); save(g,lambda:give(g,file(MY,(0,A)))); ck(g.locator('#fp li').count()==4,'ljud och takter i samma lista'); go(g); ck(on(g)=={0:A} and NOW(g)==MY and 'Restored' in st(g),'båda skrivna, fast synten startar om emellan: '+st(g)); g.context.close()
        g=beat((0,A2)); g.evaluate('b=>set(b)',MY); lb(g); save(g,lambda:give(g,hbk((0,A)))); ck(not any('rum patterns' in x for x in rows(g)),'en äldre fil: takterna nämns inte'); go(g); ck(on(g)=={0:A} and NOW(g)==MY,'och är som de var, fast synten inte hunnit spara dem'); g.context.close()
        g=beat(); g.evaluate('b=>set(b)',MY); lb(g); n,f=save(g,lambda:g.click('#fbk')); ck(f==file(MY),'inga sparade ljud: takterna ändå'); g.evaluate('b=>set(b)',OLD); save(g,lambda:give(g,f)); go(g); ck(NOW(g)==MY and not wrote(g),'och tillbaka')
        bad1=list(MY); bad1[144]=99; ck(quiet(g,lambda:give(g,file(bad1,(0,A)))) and 'damaged' in st(g) and quiet(g,lambda:give(g,file(MY+[1],(0,A)))) and 'newer' in st(g) and not wrote(g) and NOW(g)==MY,'konstiga takter i filen: inget av den används: '+st(g)); g.context.close()
        g=unit(ON,(0,A2)); save(g,lambda:give(g,file(MY,(0,A)))); ck('1.2' in g.inner_text('#fp p') and g.locator('#fp li').count()==3,'till en FM-1 med 1.1: '+g.inner_text('#fp p')); go(g); ck(on(g)=={0:A} and 'Restored' in st(g),'ljuden kommer tillbaka'); ck(quiet(g,lambda:give(g,file(MY))) and '1.2' in st(g),'bara takter i filen: '+st(g)); g.context.close()
    if STORE:
        # ---- the store: the values that came with 1.1, for all 256 in one bank, twice (uranus88.c, "The store")
        NEW={**ON,'added':[[NAME,90000]]}
        def unit2(ver,*banks,scene=ON): g=unit(scene,*banks); g.evaluate('v=>{const s=dev.reply.bind(dev);dev.reply=(c,q,p,ms)=>{if(c===2&&p[1]!==255&&p[16]===85)p[4]=v;s(c,q,p,ms)}}',ver); return g
        S1=store(5,rec(A,110,[70,1])|rec(B,200,[33,2])); S2=store(6,rec(A,110,[71,1])|rec(B,200,[33,2])|rec(A,111,[9,3]))
        ck(len(S1)==7944,'lagret är 7944 byte')
        if PART=='store':
            g=unit2(2,(0,A),(1,B),(2,S1),(3,S2)); ck([neu(g,on(g),n) for n in (110,111,200,1)]==['71,1','9,3','33,2','0,0'],'sidan läser lagret som synten gör: den nyare kopian')
            n,f=save(g,lambda:g.click('#fbk')); ck(f==hbk((0,A),(1,B),(2,S1),(3,S2),version=2),'backup: alla fyra bankerna'); ck('103 of the 256' in st(g),st(g))
            ck(quiet(g,lambda:give(g,f)) and 'already' in st(g),'samma fil tillbaka: '+st(g)); g.context.close(); FULL=f
            # to a synth without anything
            for ver in (2,1):
                g=unit2(ver); quiet(g,lambda:give(g,FULL)); t=g.inner_text('#fp p'); ck(g.locator('#fp li').count()==3 and ('version 1.1' in t)==(ver==1),'till en tom FM-1 med %s: %s %s'%('1.1' if ver==2 else '1.0.3',t,st(g))); go(g)
                o=on(g); ck('Restored' in st(g) and o[0]==A and o[1]==B and SEE(g,o)==SEE(g,{0:A,1:B,2:S1,3:S2}),'allt rätt, de nya värdena också: '+st(g)); ck(len(o)==3,'en kopia av lagret räcker'); g.context.close()
            # a file from before 1.1 with the very same sound: what the synth has kept for it must not come back
            g=unit2(2,(0,A2),(1,B),(2,store(5,rec(A,110,[70,1])|rec(B,200,[33,2]))),(3,store(6,rec(A2,110,[5,2])|rec(B,200,[33,2])))); ck(neu(g,on(g),110)=='5,2','(synten har ett annat ljud på 110)')
            save(g,lambda:give(g,hbk((0,A)))); go(g); o=on(g); ck(o[0]==A and neu(g,o,110)=='0,0' and neu(g,o,200)=='33,2','en fil från före 1.1: ljudet som i filen, utan gamla nya värden, och 129-256 har kvar sina'); g.context.close()
            g=unit2(2,(0,A),(1,B),(3,store(6,rec(A,110,[5,2])))); save(g,lambda:give(g,hbk((0,A)))); ck(g.locator('#fp li').count()==1,'samma ljud men med nya värden på synten: platsen står i listan'); go(g); ck(neu(g,on(g),110)=='0,0' and 'Restored' in st(g),'och blir som i filen'); g.context.close()
            g=unit2(2,(0,A2),(1,B),(3,store(6,rec(B,200,[5,2])))); save(g,lambda:give(g,hbk((0,A)))); go(g); ck(on(g)=={0:A,1:B,3:store(6,rec(B,200,[5,2]))},'behövs inget i lagret så rörs det inte'); g.context.close()
            # a factory sound that has a phaser: nothing in the store says it, and it is its own all the same
            fl=lambda o,no:SEE(g,o)[no-1]['neu'].split(',')[6]; OFF=store(6,{11:(s62(A,12),[0,0])})
            g=unit2(3,(0,A2),(1,B),(3,OFF)); ck(fl(on(g),12)=='0' and fl({0:A},12)=='2','(synten har phasern avstängd på 12)'); save(g,lambda:give(g,hbk((0,A),(1,B)))); go(g); ck(fl(on(g),12)=='2' and 'Restored' in st(g),'en fil med 12 orörd: phasern är på igen'); g.context.close()
            g=unit2(3,(0,A2),(1,B)); save(g,lambda:give(g,hbk((0,O0)))); go(g); o=on(g); z=SEE(g,o); ck(o[0]==O0 and z[0]['name']==OLD[0][0] and z[81]['name']=='JET STRINGS' and z[85]['name']=='URANUS RISE' and z[9]['name']=='MIN EGEN','en fil från 1.1 (den gamla listan): som den var, och de nya ljuden på tomma platser: %s'%[z[i]['name'] for i in (0,81,85,9)]); g.context.close()
            # one half of a file with the store
            g=unit2(2,(0,A2),(1,B),(3,store(6,rec(B,200,[5,2])|rec(A2,110,[8,3])))); save(g,lambda:give(g,hbk((0,A),(2,S1),version=2))); go(g); o=on(g); ck(neu(g,o,110)=='70,1' and neu(g,o,200)=='5,2','halva filen: 1-128 ur filen, 129-256 som på synten'); g.context.close()
            g=unit2(2,(0,A2)); ck(quiet(g,lambda:give(g,hbk((2,S1),version=2))) and 'no URANUS 16 sounds' in st(g),'bara lagret i filen: '+st(g)); g.context.close()
        # cut off: after each order to write, and in the middle of each bank. Every slot is the old sound whole or the new one whole
        W=store(9,rec(A2,110,[1,1])|rec(A2,112,[2,2])|rec(B,200,[3,3])); W0=store(8,rec(A2,112,[2,2])); Bn=bank(1,{200:('FRAN FILEN',{1:9}),201:('OCKSA',{2:4})}); F=hbk((0,A),(1,Bn),(2,store(3,rec(A,110,[60,1])|rec(A,111,[61,2])|rec(Bn,200,[62,3]))),version=2)
        for k in CUT if PART=='cut' else ():
            for mid in (0,1):
                g=unit2(2,(0,A2),(1,B),(2,W0),(3,W)); a=SEE(g,on(g)); save(g,lambda:give(g,F)); g.evaluate('([k,mid])=>{window.nE=0;window.nD=0;window.onCmd=(r,d)=>{if(r.cmd!==0x26)return;if(r.d[0]===0x42)nE++;if(mid&&nE===k&&r.d[0]===0x44&&++nD>9){d.dockOn=false;return false}if(!mid&&nE===k&&r.d[0]===0x45)setTimeout(()=>{d.dockOn=false},30)}}',[k,mid]); go(g)
                m=SEE(g,on(g)); g.evaluate('()=>{window.onCmd=null;dev.dockOn=true}'); z=SEE(g,dict((i,d) for i,d in ((0,A),(1,Bn),(2,store(3,rec(A,110,[60,1])|rec(A,111,[61,2])|rec(Bn,200,[62,3]))))))
                part=sum(m[i]['key']==z[i]['key']!=a[i]['key'] for i in range(256)); ck(all(m[i]['key'] in (a[i]['key'],z[i]['key']) for i in range(256)),'avbrott %s bank %d: varje plats är hel, %d av 5 bytta'%('mitt i' if mid else 'efter',k,part))
                (save(g,lambda:give(g,F)),go(g)) if part<5 else quiet(g,lambda:give(g,F)); ck([x['key'] for x in SEE(g,on(g))]==[x['key'] for x in z],'och en gång till blir allt rätt (%s)'%st(g)); g.context.close()
        if PART=='store':
            # no room: other synths' sounds have the places
            FULLS={**ON,'added':[[NAME,90000],['CS-1',50000]],'banks':[['CS-1',i,100] for i in range(9)]}
            def packed(n,*banks):
                g=unit(FULLS,*banks); g.evaluate('n=>{for(let k=9-n;k<9;k++)dev.banks[k]=null}',n); return g
            g=packed(1,(0,A2),(1,B)); ck(quiet(g,lambda:give(g,hbk((0,A)))) is False,'(en vanlig fil ryms, den byter bara)'); g.click('#fno'); g.context.close()
            g=packed(0,(0,A2),(1,B)); ck(quiet(g,lambda:give(g,FULL)) and 'no room' in st(g) and not wrote(g) and not g.locator('#fp').is_visible(),'ingen plats för lagret: '+st(g)); g.context.close()
            g=packed(1,(0,A2),(1,B)); save(g,lambda:give(g,FULL)); go(g); ck('Restored' in st(g) and neu(g,on(g),110)=='71,1','en plats räcker'); g.context.close()
            # SAVE on the synth between the store and the sounds
            g=unit2(2,(0,A2),(1,B),(3,W)); LATE=bank(0,{110:('SENT',{0:1})}); g.evaluate('d=>{window.LATE=d}',list(LATE)); save(g,lambda:give(g,F)); g.evaluate('()=>{window.onCmd=(r,d)=>{if(r.cmd===0x26&&r.d[0]===0x45&&!window.once){window.once=1;d.banks[0].data=Uint8Array.from(LATE)}}}'); n,f=save(g,lambda:g.click('#fgo'))
            ck(on(g)[0]==LATE and 'was saved on the FM-1' in g.inner_text('#fp p'),'SAVE efter att lagret skrivits: inte överskrivet, ny lista'); g.evaluate('()=>{window.onCmd=null}'); go(g); ck(neu(g,on(g),110)=='60,1' and neu(g,on(g),200)=='62,3','ett nytt ja: allt ur filen'); g.context.close()
    ck(not errs,'inga fel på sidan %s'%errs[:3]); b.close()
print('KLART' if not bad else 'FEL: %s'%bad)
