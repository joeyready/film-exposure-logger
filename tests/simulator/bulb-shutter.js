global.setTimeout=(f)=>{f();return 0;};global.setInterval=()=>0;
const as=require('assert');const h=require('fs').readFileSync('simulator/index.html','utf8');const src=h.match(/<script>([\s\S]*)<\/script>/)[1];
const el={};const mk=()=>({addEventListener(){}});global.document={getElementById:i=>i==='sdFail'?null:(el[i]??=mk()),querySelectorAll:()=>[],addEventListener(){}};global.window=mk();
const {S,action}=new Function(src+';{const o=["SWITCH ROLL","NEW ROLL","EDIT ROLL NAME","END ROLL","REVIEW ROLL","PAST ROLLS","UNDO LAST SHOT","FORMAT CARD","FILM SNAKE"];menuItems.sort((a,b)=>o.indexOf(a.name)-o.indexOf(b.name));}return {S,action}')();const A=(...x)=>x.forEach(action);const has=t=>el.screen.innerHTML.includes('>'+t+'<');
as(has('1/125'));for(let i=0;i<12;i++)A('down');as(has('30s'));A('down');as(has('B'));A('down','b6');as(S.exposures[1].startsWith('R01,1,B,f/5.6,'));
A('b5','up','up','up','up','up','b6','b5');as(S.editShutter===0);A('up','b6');as(S.exposures[1].startsWith('R01,1,30s,'));A('b5','down','b6');as(S.exposures[1].startsWith('R01,1,B,'));console.log('bulb ok');
