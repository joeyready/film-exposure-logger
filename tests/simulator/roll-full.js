global.setInterval=()=>0;global.setTimeout=(f)=>{f();return 0;};const h=require('fs').readFileSync('simulator/index.html','utf8');const src=h.match(/<script>([\s\S]*)<\/script>/)[1];
const el={};const mk=()=>({addEventListener(){}});
global.document={getElementById:i=>i==='sdFail'?null:(el[i]??=mk()),querySelectorAll:()=>[],addEventListener(){}};global.window=mk();
const {S,action}=new Function(src+';{const o=["SWITCH ROLL","NEW ROLL","EDIT ROLL NAME","END ROLL","REVIEW ROLL","PAST ROLLS","UNDO LAST SHOT","FORMAT CARD"];menuItems.splice(0,99,...o.map(n=>menuItems.find(m=>m.name===n)));}return {S,action}')();const A=(...x)=>x.forEach(action);const as=require('assert');const has=t=>el.screen.innerHTML.includes(t);
for(let i=0;i<98;i++)A('b6');as(has('Shot 99 /'));A('b6');as(has('FULL / Roll 01')&&S.exposures.length===100);
A('b6','b6');as(S.exposures.length===100&&S.rolls[0].nextFrame===100&&S.mode==='main');
A('b5','b6');as(has('R01*ISO 400  99'));A('b6');
A('b5','down','down','down','down','down','down','b6');as(has('#99'));A('b6');as(has('Shot 99 /')&&S.exposures.length===99);A('b6');as(has('FULL')&&S.exposures.length===100);
A('b5','down','b6','b6','b6','b6');as(S.exposures[100].startsWith('R02,1,'));console.log('full ok');
