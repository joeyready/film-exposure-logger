// ABOUT screen, and what happens once the card holds 99 rolls
const as = require('assert'), fs = require('fs');
const h = fs.readFileSync('simulator/index.html', 'utf8'), fw = fs.readFileSync('firmware/src/main.cpp', 'utf8');
const src = h.match(/<script>([\s\S]*)<\/script>/)[1];
global.setTimeout = (f) => { f(); return 0; }; global.setInterval = () => 0;
const el = {}, mk = () => ({ addEventListener() {} });
global.document = { getElementById: (i) => (el[i] ??= mk()), querySelectorAll: () => [], addEventListener() {} };
global.window = mk();
const { S, action, menuItems } = new Function(src + ';return {S,action,menuItems}')();
const has = (t) => el.screen.innerHTML.includes('>' + t + '<');
const pick = (name) => { S.mode = 'menu'; S.menuIndex = menuItems.findIndex((m) => m.name === name); action('b6'); };

const version = fw.match(/#define VERSION "([^"]+)"/)[1];
as(h.includes(`VERSION = "${version}"`) && h.includes(`Simulator v${version}<`));
as.equal(h.match(/MAX_ROLLS = (\d+)/)[1], fw.match(/#define MAX_ROLLS (\d+)/)[1]);

action('b6'); action('b6');                                  // R01: 2 shots
pick('END ROLL'); action('b6'); action('b6');                // R02: 1 shot
pick('ABOUT'); as(has('Active Rolls: 1') && has('Done Rolls: 1') && has('Total Shots: 3') && has('Card: OK') && !has(`Version: ${version}`));
action('up'); as.equal(S.aboutTop, 0);
for (let i = 0; i < 5; i++) action('down');
as(S.aboutTop === 4 && has(`Version: ${version}`) && has('Awesome Cameras') && !has('Total Shots: 3'));
action('up'); as(has('Total Shots: 3'));
action('b5'); as.equal(S.mode, 'menu');
el.sdFail.checked = true; pick('ABOUT'); as(has('Card: MISSING')); action('b6'); el.sdFail.checked = false;

while (S.rolls.length < 99) { pick('NEW ROLL'); as.equal(S.mode, 'newroll'); action('b6'); action('b6'); }
as.equal(S.rolls[98].id, 'R99');
pick('NEW ROLL'); as(S.mode === 'rollsfull' && has('99 ROLLS = FULL')); action('b6'); as.equal(S.mode, 'menu');
for (let i = 0; i < 97; i++) { pick('END ROLL'); as.equal(S.mode, 'confirm'); action('b6'); }
pick('END ROLL'); as.equal(S.mode, 'rollsfull'); action('b5');          // the last open roll stays open
as(S.rolls.length === 99 && S.rolls[S.currentRoll].active);
pick('ABOUT'); as(has('Active Rolls: 1') && has('Done Rolls: 98'));
console.log('about + roll limit ok');
