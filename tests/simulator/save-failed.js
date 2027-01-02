global.setInterval=()=>0;global.setTimeout=(f)=>{f();return 0;};const h=require('fs').readFileSync('simulator/index.html','utf8');const src=h.match(/<script>([\s\S]*)<\/script>/)[1];
const el={};const mk=()=>({addEventListener(){}});
global.document={getElementById:i=>el[i]??=mk(),querySelectorAll:()=>[],addEventListener(){}};global.window=mk();
const {S,action}=new Function(src+';{const o=["SWITCH ROLL","NEW ROLL","EDIT ROLL NAME","END ROLL","REVIEW ROLL","PAST ROLLS","UNDO LAST SHOT","FORMAT CARD","FILM SNAKE"];menuItems.sort((a,b)=>o.indexOf(a.name)-o.indexOf(b.name));}return {S,action}')();const A=(...x)=>x.forEach(action);const as=require('assert');const has=t=>el.screen.innerHTML.includes(t);
A('b6');el.sdFail.checked=true;const seen=new Set();
for(let i=0;i<60;i++){A('b6');as(S.mode==='savefailed'&&has('SHOT 02 NOT SAVED')&&has('CHECK SD CARD!'));seen.add(S.jokeIndex);A('up','left','b5');as(S.mode==='savefailed');A('b6');as(S.mode==='main'&&has('Shot 02 /'));}
as(seen.size===3&&S.exposures.length===2);el.sdFail.checked=false;A('b6');as(S.exposures[2].startsWith('R01,2,')&&has('Shot 03 /'));console.log('save-failed ok');
