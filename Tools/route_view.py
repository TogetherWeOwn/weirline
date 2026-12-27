"""A self-contained, offline editor report. Nothing is imported or sent by the page."""
import json
import math
import re
import zlib

QUESTIONS = [
    ('Open note',),
    ('What did you expect at that spot?', 'Walk through','Walk around','Interact','Unsure'),
    ('What did you think the last shot did?', 'Hit someone','Hit cover','Missed','Unsure'),
    ('How did the movement look?', 'Natural','Stiff','Sliding','Unsure'),
    ('What changed when you carried the motor?', 'My route','My timing','No change','Unsure'),
    ('How much pressure did you feel on the trip?', 'None','A little','A lot','Too much'),
    ('How did you know what to do?', 'The scene','The prompts','I knew before',"I didn't"),
]


def bank_label(rects, north, east):
    for index, name in ((18, 'supplies'), (19, 'sandbags'), (20, 'pipes')):
        n, e, depth, width, _, yaw = rects[index]
        c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
        x, y = north - n, east - e
        if abs(x*c + y*s) <= depth/2 + 1 and abs(y*c - x*s) <= width/2 + 1:
            return name
    return 'cover'


def render(record, report):
    from fieldnotes import OBJECTS, ROOT, SITES, validate
    validate(record)
    code = SITES.get(record['layout'])
    if code is None:
        header = (ROOT / 'Source/Weirline/Rules/WeirlineSite.h').read_text(encoding='utf-8')
        code = ''.join(row for row in header.splitlines(keepends=True) if row.startswith('    {'))
    rects = [[0]*6, [0,-935,3060,30,154,0],[-1515,0,30,1840,154,0],
             [0,935,3060,30,154,0],[1515,0,30,1840,154,0]]
    rects += [list(map(float,row.split(','))) for row in re.findall(r'\{([\d., -]+)\},',code)]
    if f"{zlib.crc32(code.encode()):08x}" != record['layout'] or len(rects) != len(OBJECTS):
        raise ValueError('The replay needs its original layout')
    banks = {i: bank_label(rects, row[7], row[8]) for i, row in enumerate(record['rows'])
             if row[0] == 2 and row[2] == 5 and row[9:11] == [2, 1]}
    content = json.dumps(dict(r=record, banks=banks, stats=report, rects=rects, labels=OBJECTS, questions=QUESTIONS),
                         ensure_ascii=True, separators=(',',':')).replace('<',r'\u003c')
    return PAGE.replace('@@DATA@@', content)


PAGE = r"""<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'">
<title>Weirline · Playtest replay</title>
<style>
*{box-sizing:border-box}body{max-width:1180px;background:#0d181b;color:#f0eee3;margin:auto;padding:20px;font:15px/1.44 system-ui}h1,h2{font:normal clamp(27px,4vw,47px) Georgia,serif;margin:8px 0}h2{font-size:24px}b,small,strong{color:#ffc26b}small{text-transform:uppercase;letter-spacing:1.6px;font-weight:bold}p{color:#bbccc8;margin:6px 0}header{margin-bottom:20px}
main{display:grid;grid-template-columns: minmax(270px,.87fr) minmax(340px,1fr);gap:18px}
section{min-width:0}article,figure{padding:14px;background:#17282a;border:1px solid #2e4445;border-radius:10px;margin:0 0 10px}
svg{display:block;width:100%;height:min(67vh,790px)}figure{position:sticky;top:10px}button,select{font:inherit;color:#f5f2e8;background:#24393b;border:1px solid #405858;border-radius:6px;padding:8px 12px;cursor:pointer}
button:hover,button:focus{border-color:#ffbb66}#play{background:#ffbf68;color:#111;min-width:96px;font-weight:650}input{width:100%;accent-color:#ffc26b}output{display:block;font:15px/1.6 ui-monospace,monospace;color:#a7e6d9}
#list{max-height:55vh;overflow:auto;scrollbar-color:#466 #233}
#list button{display:block;width:100%;margin-bottom:6px;text-align:left;overflow-wrap:anywhere;white-space:pre-wrap}#list .note{background:#183c37}#list .block{border-left:4px solid #ff9368}
#list .active{border-color:#ffc26b}p em{color:#ffb581}#time{margin-left:10px}label{cursor:pointer}footer{margin-top:8px;font-size:13px;color:#a9bfba}
@media(max-width:720px){body{padding:11px}main{display:block}figure{position:static}svg{height:44vh}#list{max-height:none}}
</style><header><small>Weirline &nbsp; / &nbsp; Private study</small><h1>Review a playtest</h1>
<p id="source"></p></header>
<main><section><figure>
<svg viewBox="-985 -1570 1970 3140" role="img" aria-label="Yard, actual movement, requested direction and last shot">
<rect x="-920" y="-1500" width="1840" height="3000" fill="#152022"/>
<g id="yard"></g>
<path id="all" fill="none" stroke="#477c76" stroke-width="10"/>
<path id="past" fill="none" stroke="#a2e8d8" stroke-width="13"/>
<g id="pins"></g>
<path id="fire" fill="none" stroke="#fb8162" stroke-width="12"/>
<circle id="actor" r="34" fill="#ffca77" stroke="#17282a" stroke-width="7"/>
<path id="move" stroke="#fff" stroke-width="10"/>
<circle id="touch" r="19" fill="#ff714a" stroke="#ffb394" stroke-width="6"/>
</svg><input id="seek" type="range" min="0" value="0" aria-label="Scrub through the game">
<button id="play">Play</button> <select id="rate" aria-label="Speed"><option value=".25">¼×</option><option selected value="1">1×</option><option value="3">3×</option></select>
<b id="time"></b><footer>Green shows travel. White shows intended movement. Orange dots mark contact. Red lines show where shots resolved. North is up.</footer>
</figure></section>
<section>
<article><small id="state"></small><h2 id="wall"></h2><output id="pose"></output><p id="held"></p><p id="results"></p></article>
<article><small>Evidence</small><p id="stats"></p><p>Holding a direction against a surface for at least 0.3 seconds with little movement is a candidate. Backing away requires opposite input and a half metre of retreat within two seconds. A deliberate stop against cover can look the same.</p></article>
<article><small>Moments</small><p>Pick a moment to inspect the lead-up. Player comments are unverified observations. No design decision is implied.</p>
<div id="list"></div></article></section></main>
<script type="application/json" id="packet">@@DATA@@</script>
<script>
"use strict";
const $=id=>document.getElementById(id);
const {r,banks,stats,rects,labels,questions}=JSON.parse($("packet").textContent);
const steps=r.rows.filter(x=>x[0]===0), start=steps[0][1], end=steps.at(-1)[1];
const t=ms=>(Math.max(0,ms-start)/1000).toFixed(2)+" s", m=x=>(x/100).toFixed(2);
const points=steps.map((s,i)=>((i===0||s[1]-steps[i-1][1]>350)?"M":"L")+s[3]+" "+(-s[2]));
const name={owner:"Local playtest",script:"SCRIPTED TEST",guest:"Invited playtest"}[r.origin];
$("source").textContent=[name, r.watch?"Crossing":"Yard",["Regular","Free","Sprint A","Sprint B"][r.pace],r.complete?"Complete":"Incomplete recording",r.build.slice(0,12),r.run.slice(0,8)].join("  ·  ");
const node=(tag,a,group="yard")=>{const el=document.createElementNS("http://www.w3.org/2000/svg",tag);for(const [k,v] of Object.entries(a))el.setAttribute(k,v);$(group).append(el);return el};
rects.forEach(([n,e,d,w,h,y],i)=>{if(!i)return;
const b=node('rect',{x:e-w/2,y:-n-d/2,width:w,height:d,transform:'rotate('+y+' '+e+' '+(-n)+')',stroke:'#92775d','stroke-width':5,fill:h>=103?'#705d50':'#49595a'});
b.id='wall-'+i;const name=node('title',{},b.id);name.textContent=labels[i];
if([5,6,9,10,12,17,19,21].includes(i))node('text',{x:e,y:-n+23,'text-anchor':'middle','font-size':50,fill:'#fff2d6'}).textContent=labels[i].split(' ')[0];
});
$("all").setAttribute("d",points.join(" "));
$("seek").max=steps.length-1;
const moments=[], shots=[];
const add=(ms,msg,cls='')=>moments.push({ms,msg,cls});
for(const b of stats.blocks){const msg=labels[b.wall]+'  ·  '+((b.end-b.start)/1000).toFixed(1)+' s'+(b.backed_away===null?' in contact':' then backed away');
add(b.start,msg,'block');node('circle',{cx:b.east,cy:-b.north,r:55,fill:'none',stroke:'#ff9664','stroke-width':10},'pins')}
for(const s of steps)if(s[17]){add(s[1],"F8 mark");node('circle',{cx:s[3],cy:-s[2],r:92,stroke:'#ffcf73','stroke-width':8,fill:'none'},'pins')}
for (const [ms,q,a,v] of r.notes) add(ms,[questions[q][0],a?questions[q][a]:'',v].filter(Boolean).join('\n'),'note');
for(const [i,row] of r.rows.entries()){
const [kind,ms,k,s,h,n,e,N,E,surf,cover,remaining]=row;
if(kind===1)add(ms,["Lift","Drop","Fit"][k]+"  ·  "+["Applied","Out of date","Out of reach","Occupied","Not carrying","Complete","Invalid"][n]);
if(kind!==2)continue;
if(k===5){
let msg=(s?'Courier':'Lookout')+'  ·  '+(surf===3?(s?(remaining?'Hit':'Hit, lookout retreated'):'Courier hit'):cover?"Blocked by "+['','metal',banks[i],'','water','timber'][surf]:"Miss")+'  ·  '+m(Math.hypot(n-N,e-E))+' m';
add(ms,msg);shots.push({ms,msg,d:'M'+e+' '+(-n)+' L'+E+' '+(-N)})}
else if([3,4,6].includes(k)) add(ms,({3:"Reload",4:"Empty trigger",6:"Lookout takes aim"})[k]);
}
if(!moments.length)add(start,'Start of play');
moments.sort((a,b)=>a.ms-b.ms);
function at(ms){let lo=0,hi=steps.length;while(lo<hi){const j=(lo+hi)>>1;if(steps[j][1]<=ms)lo=j+1;else hi=j}return Math.max(0,lo-1)}
function show(i){
const s=steps[i], [_,ms,n,e,dn,de,speed,yaw,width,sprint,stamina,tired,cargo,resolve,wall,pn,pe]=s;
$("seek").value=i;$("time").textContent=t(ms)+' / '+t(end);
$("state").textContent='Sample '+(i+1)+' · '+name;
$("wall").textContent=wall<0?'No recorded contact':labels[wall]+' · contact';
$("pose").textContent='N '+m(n)+' m   E '+m(e)+' m   '+m(speed)+' m/s';
$("held").textContent=(dn||de?'Moving '+((dn===1?'north':dn===-1?'south':'')+(de===1?'east':de===-1?'west':'')):'No movement requested')+' · '+(sprint?'Shift held':'Shift released')+' · '+stamina+'% reserve'+(tired?' · winded':'')+' · '+['motor down','carrying','fitted'][cargo]+' · facing '+yaw+'° · '+m(width)+' m view';
$("past").setAttribute('d',points.slice(0,i+1).join(' '));
for(const [id,x,y] of [['actor',e,-n],['touch',pe,-pn]]){$(id).setAttribute('cx',x);$(id).setAttribute('cy',y)}
$("touch").style.display=wall>0?'':'none';
$("move").setAttribute('d','M'+e+' '+(-n)+' l'+(de*107)+' '+(-dn*107));
const shot=shots.findLast(o=>o.ms<=ms);
$("fire").setAttribute('d',shot&&ms-shot.ms<950?shot.d:'');
$("results").textContent=shot?'Last shot at '+t(shot.ms)+'  ·  '+shot.msg:'';
}
let playing=false,stamp=0,base=0;
function pause(){playing=false;$('play').textContent='Play'}
function frame(now){if(!playing)return;const ms=base+(now-stamp)*Number($('rate').value);show(at(ms));if(ms>=end)pause();else requestAnimationFrame(frame)}
$('play').onclick=()=>{if(playing)return pause();let i=Number($('seek').value);if(i===steps.length-1)i=0;stamp=performance.now();base=steps[i][1];playing=true;$('play').textContent='Pause';requestAnimationFrame(frame)};
$('seek').oninput=()=>{pause();show(Number($('seek').value))};
$('rate').onchange=()=>{base=steps[Number($('seek').value)][1];stamp=performance.now()};
for(const x of moments){const b=document.createElement('button');b.className=x.cls;b.textContent=t(x.ms)+'   '+x.msg;b.onclick=()=>{pause();document.querySelectorAll('.active').forEach(el=>el.classList.remove('active'));b.classList.add('active');show(at(x.ms))};$('list').append(b)}
$('stats').textContent=[stats.samples+" samples",stats.gaps+" gaps over 350 ms",stats.blocks.length+" possible obstructions",stats.marks.length+" marks",r.notes.length+" responses",stats.min_reserve+"% lowest reserve"].join("  ·  ");
show(at(r.notes[0]?.[0]??stats.marks[0]??stats.blocks[0]?.start??start));
</script></html>"""
