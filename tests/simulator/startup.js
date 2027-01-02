global.setInterval=()=>0;const as=require('assert');const h=require('fs').readFileSync('simulator/index.html','utf8');const src=h.match(/<script>([\s\S]*)<\/script>/)[1];
function boot(fail){let fire;global.setTimeout=(f,ms)=>{as(ms===2000);fire=f;};const el={};const mk=()=>({addEventListener(){}});
global.document={getElementById:i=>el[i]??=mk(),querySelectorAll:()=>[],addEventListener(){}};global.window=mk();(el.sdFail=mk()).checked=fail;
return {...new Function(src+';{const o=["SWITCH ROLL","NEW ROLL","EDIT ROLL NAME","END ROLL","REVIEW ROLL","PAST ROLLS","UNDO LAST SHOT","FORMAT CARD","FILM SNAKE"];menuItems.sort((a,b)=>o.indexOf(a.name)-o.indexOf(b.name));}return {S,action}')(),el,fire:()=>fire(),has:t=>el.screen.innerHTML.includes(t)};}
let b=boot(false);as(b.has('Film Exposure Logger')&&b.has('By: Awesome Cameras'));b.action('b6');as(b.S.mode==='welcome'&&b.S.exposures.length===1);b.fire();as(b.S.mode==='main');
b=boot(true);b.fire();as(b.has('NO SD CARD')&&b.has('SKIP')===false);b.action('b6');as(b.S.mode==='nocard');b.el.sdFail.checked=false;b.action('b6');as(b.S.mode==='main'&&b.S.exposures.length===1);
b=boot(true);b.fire();b.action('b5');as(b.S.mode==='main');b.action('b6');as(b.S.mode==='savefailed');console.log('startup ok');
