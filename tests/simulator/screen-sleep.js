const as=require('assert');const h=require('fs').readFileSync('simulator/index.html','utf8');const src=h.match(/<script>([\s\S]*)<\/script>/)[1];
let now=0,q=[];global.setTimeout=(f,ms)=>{const t={f,at:now+ms};q.push(t);return t;};global.clearTimeout=t=>{q=q.filter(x=>x!==t)};global.setInterval=(f,ms)=>{const g=()=>{f();setTimeout(g,ms)};setTimeout(g,ms);};
const run=ms=>{const e=now+ms;for(;;){q.sort((a,b)=>a.at-b.at);if(q[0].at>e)break;const t=q.shift();now=t.at;t.f();}now=e;};
Object.defineProperty(globalThis,'performance',{value:{now:()=>now},configurable:true});
const el={};const mk=()=>({addEventListener(){}});global.document={getElementById:i=>i==='sdFail'?null:(el[i]??=mk()),querySelectorAll:()=>[],addEventListener(){}};global.window=mk();(el.sleepSim=mk()).checked=true;
const {S,startHold,stopHold}=new Function(src+';{const o=["SWITCH ROLL","NEW ROLL","EDIT ROLL NAME","END ROLL","REVIEW ROLL","PAST ROLLS","UNDO LAST SHOT","FORMAT CARD","FILM SNAKE"];menuItems.sort((a,b)=>o.indexOf(a.name)-o.indexOf(b.name));}return {S,startHold,stopHold}')();const press=a=>{startHold(a,a);run(50);stopHold();};const c=()=>el.screen.className??'screen';
run(2000);press('b6');run(4500);as(c()==='screen');run(1000);as(c()==='screen dim');
press('b6');as(c()==='screen'&&S.exposures.length===3);            // dim: buttons work
run(10500);as(c()==='screen off');press('b6');as(c()==='screen'&&S.exposures.length===3);press('b6');as(S.exposures.length===4); // off: first press only wakes
run(10500);const sh=S.shutterIndex;startHold('up','u');run(3000);stopHold();as(S.shutterIndex===sh&&c()==='screen');
startHold('up','u');run(40000);as(c()==='screen');stopHold();run(10500);as(c()==='screen off');el.sleepSim.checked=false;run(300);as(c()==='screen');run(600000);as(c()==='screen');press('b6');as(S.exposures.length===5);console.log('sleep sim ok');
