global.setInterval=()=>0;const as=require('assert');const h=require('fs').readFileSync('simulator/index.html','utf8');const src=h.match(/<script>([\s\S]*)<\/script>/)[1];
let now=0,q=[];global.setTimeout=(f,ms)=>{const t={f,at:now+ms};q.push(t);return t;};global.clearTimeout=t=>{q=q.filter(x=>x!==t)};
const run=ms=>{const e=now+ms;for(;;){q.sort((a,b)=>a.at-b.at);if(!q[0]||q[0].at>e)break;const t=q.shift();now=t.at;t.f();}now=e;};
Object.defineProperty(globalThis,'performance',{value:{now:()=>now},configurable:true});
const el={};const mk=()=>({addEventListener(){}});global.document={getElementById:i=>i==='sdFail'?null:(el[i]??=mk()),querySelectorAll:()=>[],addEventListener(){}};global.window=mk();
const {S,startHold,stopHold}=new Function(src+';{const o=["SWITCH ROLL","NEW ROLL","EDIT ROLL NAME","END ROLL","REVIEW ROLL","PAST ROLLS","UNDO LAST SHOT","FORMAT CARD"];menuItems.splice(0,99,...o.map(n=>menuItems.find(m=>m.name===n)));}return {S,startHold,stopHold}')();const press=a=>{startHold(a,a);run(50);stopHold();};
run(2000);press('b6');press('b6');press('b5');for(let i=0;i<7;i++)press('down');as(S.menuIndex===7);
startHold('b6','x');run(5000);as(S.mode==='format'&&S.rolls[0].nextFrame===3);stopHold();   // the opening press never formats
startHold('b6','x');run(2900);as(S.formatHeld>2800);stopHold();run(5000);as(S.mode==='format'&&S.formatHeld===0&&S.exposures.length===3); // early release
startHold('b6','x');run(1500);startHold('b5','y');run(5000);stopHold();as(S.mode==='menu'&&S.exposures.length===3);
press('b6');startHold('b6','x');run(3050);as(S.mode==='formatting');press('b6');run(1500);as(S.mode==='formatted');run(1500);stopHold();
as(S.mode==='main'&&S.exposures.length===1&&S.rolls.length===1&&S.rolls[0].id==='R01'&&S.rolls[0].nextFrame===1&&S.rollEvents.length===2);console.log('format sim ok');
