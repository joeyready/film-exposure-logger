// Film Snake: rules, steering, pausing and a game that fills the whole board
const as = require('assert'), fs = require('fs');
const h = fs.readFileSync('simulator/index.html', 'utf8'), fw = fs.readFileSync('firmware/src/main.cpp', 'utf8');
const src = h.match(/<script>([\s\S]*)<\/script>/)[1];
let now = 0;
global.setTimeout = (f) => { f(); return 0; }; global.setInterval = () => 0;
Object.defineProperty(globalThis, 'performance', { value: { now: () => now }, configurable: true });
const el = {}, mk = () => ({ addEventListener() {} });
global.document = { getElementById: (i) => i === 'sdFail' ? null : (el[i] ??= mk()), querySelectorAll: () => [], addEventListener() {} };
global.window = mk();
const { S, G, action, updateSnake, isRepeatable, snakeStepMs, startHold, stopHold, newSnakeGame, render } = new Function(src + ';return {S,G,action,updateSnake,isRepeatable,snakeStepMs,startHold,stopHold,newSnakeGame,render}')();
const step = () => { now += 260; updateSnake(); };
const has = (t) => el.screen.innerHTML.includes(t);
const open = () => { newSnakeGame(); S.mode = 'snake'; render(); G.film = [0, 0]; };

// Same numbers as the firmware
for (const k of ['COLS', 'ROWS', 'START', 'SLOW_MS', 'FASTER_MS', 'FAST_MS', 'BOOST_MS', 'HOLD_MS'])
  as.equal(h.match(new RegExp(`SNAKE_${k} = (\\d+)`))[1], fw.match(new RegExp(`#define SNAKE_${k}\\s+(\\d+)`))[1], k);

open(); as(S.mode === 'snake' && has('EAT THE FILM') && !isRepeatable('up'));
step(); as.deepEqual(G.body[0], [8, 4]);                          // waits for the player
action('left'); step(); as.deepEqual(G.body[0], [9, 4]);          // can't reverse
now += 259; updateSnake(); as.deepEqual(G.body[0], [9, 4]);       // not due yet
action('up'); action('left'); step(); step(); as.deepEqual(G.body[0], [8, 3]);   // quick turns both count
action('b6'); as(has('PAUSED')); step(); as.deepEqual(G.body[0], [8, 3]);
action('b6'); for (let i = 0; i < 8; i++) step(); as.deepEqual(G.body[0], [0, 3]); as.equal(G.state, 'playing');
step(); as(G.state === 'lost' && has('LIGHT LEAK!'));             // wall
action('up'); as.equal(G.state, 'lost'); action('b6'); as.equal(G.state, 'playing');

open(); G.film = [9, 4]; action('b6'); step(); as(G.body.length === 4 && has('>  1<'));   // eating grows by one
action('down'); action('left'); step(); step(); action('up'); step(); as.equal(G.state, 'playing'); // into the cell the tail just left
open(); for (let x = 9; x < 11; x++) { G.film = [x, 4]; action(x === 9 ? 'b6' : 'right'); step(); } G.film = [0, 0];
action('down'); action('left'); step(); step(); action('up'); step(); as.equal(G.state, 'lost');     // into its own body

// Holding the arrow it's moving in boosts; a tap, another arrow or letting go doesn't
const moved = (ms) => { const x = G.body[0][0]; for (let i = 0; i < ms; i += 10) { now += 10; updateSnake(); } return G.body[0][0] - x; };
open(); action('b6'); as.equal(moved(520), 2);
startHold('right', 'k'); as.equal(moved(190), 0); as(moved(400) >= 6); stopHold(); as(moved(520) <= 2);
open(); action('b6'); startHold('left', 'k'); as.equal(moved(780), 3); stopHold();
open(); action('b6'); startHold('up', 'k'); now += 260; updateSnake(); as.deepEqual(G.body[0], [8, 3]);
now += 60; updateSnake(); as.deepEqual(G.body[0], [8, 2]); stopHold();   // turned, then boosts in the new direction

// Follow a path through every cell until the board is full, checking the speed on the way
const speed = {};
const next = ([x, y]) => y === 0 ? (x ? 'left' : 'down') : x % 2 === 0 ? (y < 8 ? 'down' : 'right') : y > 1 || x === 25 ? 'up' : 'right';
open(); action('b6');
for (let i = 0; i < 99999 && G.state === 'playing'; i++) { const d = next(G.body[0]); if (d !== G.dir) action(d); speed[G.body.length - 3] = snakeStepMs(); step(); }
as(G.state === 'won' && has('>231<') && has('NO ROOM LEFT!'));
as.deepEqual([0, 9, 10, 19, 20, 59, 60, 230].map((n) => speed[n]), [260, 260, 230, 230, 200, 110, 80, 80]);
action('b5'); as.equal(S.mode, 'menu');
as(S.exposures.length === 1 && S.rollEvents.length === 2);        // nothing logged
console.log('film snake ok');
