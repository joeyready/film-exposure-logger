global.setInterval=()=>0;global.setTimeout=(f)=>{f();return 0;};
const as=require('assert');const h=require('fs').readFileSync('simulator/index.html','utf8');const src=h.match(/<script>([\s\S]*)<\/script>/)[1];
const el={};const mk=()=>({addEventListener(){}});global.document={getElementById:i=>i==='sdFail'?null:(el[i]??=mk()),querySelectorAll:()=>[],addEventListener(){}};global.window=mk();
const {S,action}=new Function(src+';{const o=["SWITCH ROLL","NEW ROLL","EDIT ROLL NAME","END ROLL","REVIEW ROLL","PAST ROLLS","UNDO LAST SHOT","FORMAT CARD"];menuItems.splice(0,99,...o.map(n=>menuItems.find(m=>m.name===n)));}return {S,action}')();const A=(...x)=>x.forEach(action);const has=t=>el.screen.innerHTML.includes(t);
const past=()=>A('b5','down','down','down','down','down','b6');const end=()=>A('b5','down','down','down','b6','b6');
past();as(S.mode==='past'&&has('No past rolls yet'));A('up','down');A('b6');as(S.mode==='menu');A('b5');
A('b6','b6','b6');end();as(S.currentRoll===1);A('b6');            // R01: 3 shots, ended; R02: 1 shot
past();as(has('R01 ISO 400   3')&&!has('R02'));A('b6');as(S.mode==='shots'&&has('ROLL 01')&&has('#03')&&!has('#04'));
const b=[...S.exposures];A('up','b5');as(has('Shot 02 / Roll 01'));A('up','b6');const c=b[2].split(',');c[2]='1/250';b[2]=c.join(',');as.deepEqual(S.exposures,b);
as(S.mode==='shots'&&has('ROLL 01'));A('b6');as(S.mode==='past');A('b5');as(S.mode==='menu');A('b5');as(has('Shot 02 / Roll 02')&&S.currentRoll===1);
for(let i=0;i<5;i++)end();                                         // R02..R06 ended
past();as(has('R06')&&has('R03')&&!has('R02')&&has('▼'));A('down','down','down','down');as(has('R02')&&!has('R06'));for(let i=0;i<5;i++)A('down');as(S.pastCursor===5&&has('R01'));
A('up','b6');as(has('ROLL 02')&&has('#01'));A('b6');for(let i=0;i<9;i++)A('up');A('b6');as(has('No shots yet'));A('b5');as(S.mode==='past');A('b5','b5');
A('b6');A('b5','down','down','down','down','b6');as(has('ROLL 07')&&has('#01'));A('b6');as(S.mode==='main');console.log('past rolls ok');
