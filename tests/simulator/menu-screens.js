global.setTimeout=(f)=>{f();return 0;};global.setInterval=()=>0;
const as=require('assert');const h=require('fs').readFileSync('simulator/index.html','utf8');const src=h.match(/<script>([\s\S]*)<\/script>/)[1];
const el={};const mk=()=>({addEventListener(){}});global.document={getElementById:i=>i==='sdFail'?null:(el[i]??=mk()),querySelectorAll:()=>[],addEventListener(){}};global.window=mk();
const {S,action}=new Function(src+';{const o=["SWITCH ROLL","NEW ROLL","EDIT ROLL NAME","END ROLL","REVIEW ROLL","PAST ROLLS","UNDO LAST SHOT","FORMAT CARD"];menuItems.splice(0,99,...o.map(n=>menuItems.find(m=>m.name===n)));}return {S,action}')();const A=(...x)=>x.forEach(action);const has=t=>el.screen.innerHTML.includes(t);const more=c=>el.screen.innerHTML.split(c).length-1===2;const sel=()=>el.screen.innerHTML.match(/class="inv">.*?>([^<]+)</)[1];
A('b5');as(sel()==='SWITCH ROLL'&&!has('&gt;'));A('up');as(sel()==='SWITCH ROLL');for(let i=0;i<9;i++)A('down');as(sel()==='FORMAT CARD');for(let i=0;i<9;i++)A('up');as(sel()==='SWITCH ROLL'); // stops at both ends

A('b6');as(has('R01*ISO 400   0')&&has('No others open'));A('up','down');as(S.pickIndex===0);A('b5','b5');
A('b5','down','down','down','b6');as(has('End R01?')&&has('New roll ISO 400')&&!has('▼')&&has('BACK = CANCEL'));A('b5','b5');
for(let i=0;i<5;i++)A('b5','down','b6','b6','b6');                    // R02..R06
A('b6','b6');A('b5','b6');as(sel()==='R06*ISO 400   2'&&more('▲')&&!more('▼')&&!has('No others'));A('down');as(S.pickIndex===5);
A('up','up','up');as(sel().startsWith('R03')&&has('R06'));A('up');as(sel().startsWith('R02')&&!has('R06')&&more('▼'));for(let i=0;i<5;i++)A('up');as(S.pickIndex===0);A('down','b6');as(S.currentRoll===1);
A('b5','down','down','down','b6');as(has('Next roll: R01'));A('b6');as(S.currentRoll===0);A('b5','down','down','down','b6');as(has('Next roll: R03'));A('b6');as(S.rolls[S.currentRoll].id==='R03');console.log('menu cleanup ok');
