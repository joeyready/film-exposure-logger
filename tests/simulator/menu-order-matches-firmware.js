global.setTimeout=(f)=>{f();return 0;};global.setInterval=()=>0;
const fs=require('fs'),as=require('assert');const h=fs.readFileSync('simulator/index.html','utf8'),fw=fs.readFileSync('firmware/src/main.cpp','utf8');const src=h.match(/<script>([\s\S]*)<\/script>/)[1];
const el={};const mk=()=>({addEventListener(){}});global.document={getElementById:i=>i==='sdFail'?null:(el[i]??=mk()),querySelectorAll:()=>[],addEventListener(){}};global.window=mk();
const {S,action,menuItems}=new Function(src+';return {S,action,menuItems}')();
const want={"UNDO LAST SHOT":["undo","openUndo"],"REVIEW ROLL":["shots","openReviewRoll"],"SWITCH ROLL":["pick","openSwitchRoll"],"NEW ROLL":["newroll","openNewRoll"],"END ROLL":["confirm","openEndRoll"],"EDIT ROLL NAME":["nickname","openEditName"],"PAST ROLLS":["past","openPastRolls"],"FORMAT CARD":["format","openFormatCard"],"FILM SNAKE":["snake","openFilmSnake"],"ABOUT":["about","openAbout"]};
as(menuItems.every(m=>want[m.name]));
menuItems.forEach((m,i)=>{S.mode='main';action('b5');for(let k=0;k<i;k++)action('down');as(el.screen.innerHTML.includes(m.name));action('b6');as.equal(S.mode,want[m.name][0]);});
const rows=[...fw.match(/menuItems\[\] = \{([\s\S]*?)\n\};/)[1].replace(/\/\/.*/g,"").matchAll(/\{"([^"]+)",\s*(\w+)\}/g)].map(x=>[x[1],x[2]]);
as.deepEqual(rows,menuItems.map(m=>[m.name,want[m.name][1]]));as(rows.every(r=>r[0].length<=14));console.log('menu order ok, firmware and simulator match');
