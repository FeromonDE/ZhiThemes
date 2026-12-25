const assert = require('node:assert/strict');
const fs = require('node:fs'), path = require('node:path');
const src = fs.readFileSync(path.join(__dirname, 'theme.js'), 'utf8');
const start = src.indexOf('  function playTimeTitle()');
const end = src.indexOf('  function HomePlayTime()', start);
assert(start >= 0 && end > start);
const T = {viewerId: 'PPSA12345', focusedId: 'CUSA00001', space: 'game'};
const g = {}, listeners = [() => {}];
const build = new Function('T','FOLDER','stripGame','APP','THEME','PLAIN','globalThis','playListeners','setTimeout',
  src.slice(start, end) + '\nreturn {playTimeTitle, playedTimeText};');
let folderGame = null;
const {playTimeTitle, playedTimeText} = build(T,'FOLDER',() => folderGame,'home',{playTimeOn:true},false,g,listeners,fn=>fn());
assert.equal(playedTimeText(88500,'ru-RU'), 'Время игры: 24 ч 35 мин');
assert.equal(playedTimeText(88500,'de-DE'), 'Spielzeit: 24 Std. 35 Min.');
assert.equal(playedTimeText(3600,'en'), 'Play time: 1 h');
assert.equal(playedTimeText(0,'en'), 'Play time: 0 min');
assert.equal(playedTimeText(-1,'en'), 'Play time: —');
assert.equal(playTimeTitle(),'PPSA12345');
g.__ztPlaytime('CUSA00001',100,42);
assert.equal(T.playTimeSample,undefined);
g.__ztPlaytime('PPSA12345',3600,42);
assert.deepEqual(T.playTimeSample,{id:'PPSA12345',seconds:3600,user:42});
g.__ztPlaytime('PPSA12345',-1,43);
assert.equal(T.playTimeSample.seconds,-1);
T.viewerId = 'NPXS40071'; T.focusedId = 'NPXS40071';
assert.equal(playTimeTitle(),'');
T.space = 'media'; T.viewerId = 'PPSA12345';
assert.equal(playTimeTitle(),'');
T.space = 'game'; T.viewerId = 'FOLDER42'; T.folderSel = 'FOLDER42';
assert.equal(playTimeTitle(),'');
folderGame = {game:{id:'CUSA00001'}};
assert.equal(playTimeTitle(),'CUSA00001');
const editor = fs.readFileSync(path.join(__dirname, 'editor.html'),'utf8');
for (const k of ['On','X','Y','FontSize','Color','Bg','BgOpacity','Corners']) {
  assert(src.includes('playTime'+k+':'));
  assert(editor.includes('playTime'+k+':'));
}
console.log('Play time UI tests passed: seconds, localisation, focus, folders, profile changes and editor.');
