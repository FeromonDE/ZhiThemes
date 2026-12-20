const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const src=fs.readFileSync(path.join(__dirname,'theme.js'),'utf8');
function section(a,b){const x=src.indexOf(a),y=src.indexOf(b,x);assert(x>=0&&y>x);return src.slice(x,y);}
let cleanup,openCalls=[],focusCalls=0,returnCalls=0,hubCalls=0,empty=false,rowAvailable=true;
const T={space:'game',trophyUser:7,focusedId:'PPSA00001',React:{
  useRef:()=>({current:null}),
  useEffect:fn=>{cleanup=fn();},
  createElement:(type,props,children)=>({type,props,children})
},rn:{View:'View'},FocusLayer:'FocusLayer',useLink:link=>()=>openCalls.push(link)};
const THEME={fakeTrophies:true,fakeTrophiesY:600,fakeTrophiesFontSize:27};
const api=new Function('T','THEME','rowGameId','favEmptyNow','folderIsOpen','fontSize','rowMid',
  'pressed','taken','take','focusRow','hubEmpty','log',
  section('  function trophyValue(', '  /* Production RNPS')+
  section('  function homeTrophyLink(', '  function HomeTrophies()')+
  '\nreturn {homeTrophyLink,homeTrophyDirection,HomeTrophyLink,focusHomeTrophies};'
)(T,THEME,id=>/^(PPSA|CUSA)\d{5}$/.test(id)?id:'',()=>empty,()=>!!T.folderOpen,v=>v,()=>210,
  e=>e.keyEventType==='Down',e=>!!e.__zt,e=>{e.__zt=true;},()=>{returnCalls++;return rowAvailable;},()=>!T.hubDown,()=>{});
const a={id:'PPSA00001',e:[0,1,2,3],link:'pstc:browse?comm=NPWR12345_00'};
const b={id:'CUSA00002',e:[0,0,0,1],link:'pstc:browse?comm=NPWR54321_00&gen=1'};
T.trophies=a;
assert.equal(api.homeTrophyLink(a),a.link);
let el=api.HomeTrophyLink({data:a,link:a.link,children:[]});
assert.equal(el.type,'FocusLayer');const card=el.children.props;
assert.equal(card.focusable,true);card.ref.current={focus(){focusCalls++;}};
assert.equal(el.props.focusCustomSettings.canMoveLeft,false);
assert.equal(el.props.focusCustomSettings.canMoveRight,false);
for(const handler of [card.onLeftKeyDown,card.onRightKeyDown]){
  for(const kind of ['Down','Repeat']){
    const event={keyEventType:kind};
    assert.equal(handler(event),false,'horizontal key never moves focus');
    assert.equal(event.__zt,true);
  }
}
assert.equal(focusCalls,0);assert.equal(returnCalls,0);assert.deepEqual(openCalls,[]);

assert.equal(api.focusHomeTrophies('up',{keyEventType:'Down'}),false);
const down={keyEventType:'Down'};
assert.equal(api.focusHomeTrophies('down',down),true);assert.equal(down.__zt,true);assert.equal(focusCalls,1);
assert.equal(api.focusHomeTrophies('down',{keyEventType:'Repeat'}),true);assert.equal(focusCalls,1);
assert.equal(card.onEnterKeyDown({keyEventType:'Down'}),false);
card.onEnterKeyDown({keyEventType:'Repeat'});assert.deepEqual(openCalls,[a.link]);
assert.equal(card.onBackKeyDown({keyEventType:'Down'}),false);assert.equal(returnCalls,1);
T.hubDown=()=>hubCalls++;T.hubLayerRef={current:{focus(){hubCalls++;}}};
assert.equal(el.props.focusCustomSettings.canMoveDown,false,'native layer cannot fall into hub');
for(const kind of ['Down','Repeat']){
  const key={keyEventType:kind};
  assert.equal(card.onDownKeyDown(key),false,'down from card is always consumed');
  assert.equal(key.__zt,true,'down from card cannot bubble to the row or hub');
}
assert.equal(hubCalls,0,'even a present hub layer is never entered from the shortcut');
delete T.hubLayerRef;
const noLayer={keyEventType:'Down'};
assert.equal(card.onDownKeyDown(noLayer),false,'missing hub layer never lets down through');
assert.equal(noLayer.__zt,true);
assert.equal(card.onUpKeyDown({keyEventType:'Down'}),false);
assert.equal(returnCalls,2,'up returns to original game');
rowAvailable=false;
const cannotReturn={keyEventType:'Down'};
assert.equal(card.onUpKeyDown(cannotReturn),false,'failed return cannot fall through to native hub');
assert.equal(cannotReturn.__zt,true);
rowAvailable=true;
// Spatially closest game is deliberately first; only the source game ID
// is selected by the native Strand even after its position has changed.
const selected=[];
T.rowData=[b,{id:'PPSA99999'},a];
T.strandRefGame={current:{focus(index,userInitiated){selected.push([T.rowData[index].id,index,userInitiated]);}}};
assert.equal(card.onUpKeyDown({keyEventType:'Down'}),false);
assert.deepEqual(selected,[[a.id,2,true]]);
T.rowData=[a,b];
assert.equal(card.onBackKeyDown({keyEventType:'Down'}),false);
assert.deepEqual(selected,[[a.id,2,true],[a.id,0,true]]);
for(const handler of [card.onLeftKeyDown,card.onRightKeyDown])handler({keyEventType:'Down'});
assert.equal(selected.length,2,'horizontal keys cannot choose any game');
delete T.strandRefGame;delete T.rowData;
T.focusedId=b.id;T.trophies=b;
assert.equal(api.focusHomeTrophies('down',{keyEventType:'Down'}),false,'stale target not focused');
card.onEnterKeyDown({keyEventType:'Down'});assert.deepEqual(openCalls,[a.link],'old card cannot open another game');
cleanup();assert.equal(T.homeTrophyTarget,null);
THEME.fakeTrophiesY=0;assert.equal(api.homeTrophyDirection(),'up');
el=api.HomeTrophyLink({data:b,link:b.link,children:[]});
const other=el.children.props;other.ref.current={focus(){focusCalls++;}};
assert.equal(el.props.focusCustomSettings.canMoveUp,false,'card above row also stops outward direction');
const up={keyEventType:'Down'};
assert.equal(other.onUpKeyDown(up),false);assert.equal(up.__zt,true);
assert.equal(other.onDownKeyDown({keyEventType:'Down'}),false,'card above row returns down to the game');
assert.equal(hubCalls,0);
assert.equal(api.focusHomeTrophies('up',{keyEventType:'Down'}),true);
other.onEnterKeyDown({keyEventType:'Down'});assert.deepEqual(openCalls,[a.link,b.link]);
T.trophyUser=8;other.onEnterKeyDown({keyEventType:'Down'});assert.deepEqual(openCalls,[a.link,b.link]);
T.trophyUser=7;T.space='media';assert.equal(api.homeTrophyLink(b),'');
T.space='game';empty=true;assert.equal(api.homeTrophyLink(b),'');empty=false;
T.qrOpen=true;assert.equal(api.homeTrophyLink(b),'');T.qrOpen=false;
T.folderOpen=true;assert.equal(api.focusHomeTrophies('up',{keyEventType:'Down'}),false);T.folderOpen=false;
assert.equal(api.homeTrophyLink({...b,link:'pstc:browse'}),'');
assert.equal(api.homeTrophyLink({...b,none:true}),'');
cleanup();assert.equal(T.homeTrophyTarget,null);
console.log('Home trophy shortcut tests passed: direct launch, focus directions, repeat/back, horizontal lock, exact return, no hub fallthrough, per-game and per-user isolation.');
