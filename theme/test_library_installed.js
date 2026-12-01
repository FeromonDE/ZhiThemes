const assert = require('node:assert/strict');
const { execFileSync } = require('node:child_process');
const fs = require('node:fs');
const path = require('node:path');

const source = fs.readFileSync(path.join(__dirname, 'theme.js'), 'utf8');
const home = source.slice(source.indexOf('  var homeRowGamesSent'), source.indexOf('  function atFirstTile('));
const library = source.slice(source.indexOf('  function collectionGameId('), source.indexOf('  /* Game/App Library grid like the row.'));
assert(home.includes('function rowDataSeen') && library.includes('function collectionGridType'));

const titles = Array.from({ length: 30 }, (_, index) => (index % 2 ? 'CUSA' : 'PPSA') + String(index + 1).padStart(5, '0'));
const messages = [];
const rowDataSeen = new Function('T', 'PLAIN', 'rowSpace', 'console', home + '\nreturn rowDataSeen;')(
  { trophyUser: 7 }, false, data => data.space, { log: line => messages.push(line) }
);
function renderRow(ids, space) {
  const tiles = ids.map(id => ({ id }));
  tiles.space = space;
  rowDataSeen({ selectedItem: ids[0], data: tiles, keyExtractor: item => item.id, renderItem() {} });
}
renderRow([...titles.slice(0, 20), 'ZTFOLDER0', 'NPXS40071'], 'game');
renderRow(titles.slice(0, 20).reverse(), 'game');
renderRow(titles.slice(20), 'media');
renderRow(titles.slice(19), null);
renderRow(titles.slice(0, 12), 'game');
assert.equal(messages.length, 2, 'only a change in Games row membership is sent');
const [rowOf20, rowOf12] = messages.map(line => line.split('7:')[1]);
assert.deepEqual(rowOf20.split(','), titles.slice(0, 20).sort());
assert.deepEqual(rowOf12.split(','), titles.slice(0, 12).sort());

const global = { __ztLibraryRow: rowOf20, __ztHubId: 3 };
const effects = [];
let state;
const React = {
  cloneElement: (element, patch) => ({ ...element, props: { ...element.props, ...patch } }),
  createElement: (type, props, children) => ({ type, props: { ...props, children } }),
  forwardRef: component => component,
  createContext: () => ({ Provider: 'CollectionProvider' }),
  useContext: () => true,
  useState(initial) {
    state ??= initial;
    return [state, value => { state = value; }];
  },
  useEffect: effect => { if (!effects.length) effects.push(effect()); }
};
const { filterCollectionGrid, collectionGridType } = new Function('T', 'APP', 'PLAIN', 'rowGameId', 'globalThis',
  'setTimeout', 'setInterval', 'clearInterval', 'console', 'done', library + '\nreturn { filterCollectionGrid, collectionGridType };'
)({ React, done: {} }, 'library', false, id => typeof id === 'string' && /^(PPSA|CUSA)\d{5}$/.test(id) ? id : '',
  global, callback => callback(), () => 1, () => {}, { log: line => messages.push(line) }, () => {});

const storage = ids => ({
  title: { type: 'RCTVirtualTextObject', props: { id: 'msgid_console_storage_num', values: [ids.length] } },
  items: ids.map(titleId => ({ data: { titleId } }))
});
const data = [storage(titles)];
const focus = { sectionIndex: 0, itemIndex: 23 };
const ref = {};
const Grid = () => {};
const wrapper = collectionGridType(Grid);
const renderGrid = (props, forwardedRef) => wrapper(props, forwardedRef).props.children;
const first = renderGrid({ data, initialFocusItem: focus }, ref);
assert.equal(first.type, Grid);
assert.equal(first.props.ref, ref);
assert.deepEqual(first.props.data[0].items.map(item => item.data.titleId), titles.slice(20));
assert.equal(first.props.data[0].title.props.values[0], 10);
assert.deepEqual(first.props.initialFocusItem, { sectionIndex: 0, itemIndex: 3 });
assert.equal(data[0].items.length, 30, 'source sections and order are preserved');
assert.equal(data[0].title.props.values[0], 30);
assert.equal(messages.at(-1), 'THEME-ROW-ASK 3 ' + rowOf20);

global.__themeLibraryRow(rowOf12);
assert.equal(renderGrid({ data }, ref).props.data[0].items.length, 18);
const twoDisks = [storage(titles.slice(0, 12)), storage(titles.slice(12))];
const split = filterCollectionGrid(twoDisks, { sectionIndex: 1, itemIndex: 3 }, rowOf12);
assert.deepEqual(split.initialFocusItem, { sectionIndex: 0, itemIndex: 3 });
assert.equal(split.data.length, 1);
assert.equal(split.data[0], twoDisks[1]);
assert.deepEqual(filterCollectionGrid([storage(titles.slice(0, 12))], focus, rowOf12).data, []);
assert.equal(filterCollectionGrid([{ data: [{ id: 'unrecognised' }] }], focus, rowOf12), null);
global.__themeLibraryRow('');
assert.equal(renderGrid({ data }, ref).props.data, data, 'a missing row snapshot restores the full list');
const flat = data[0].items;
const flatFocus = { itemIndex: 23 };
assert.deepEqual(filterCollectionGrid(flat, flatFocus, rowOf20), {
  data: flat.slice(20), initialFocusItem: { itemIndex: 3 }
});
effects[0]();

const integrated = JSON.parse(execFileSync(process.execPath, [
  path.join(__dirname, 'theme_harness.js'), path.join(__dirname, 'theme.js')
], {
  encoding: 'utf8',
  env: { ...process.env, THEME_APP: 'library', HARNESS_HOOKS: '1',
         HARNESS_LIBRARY_COLLECTION_ROW: rowOf20, HARNESS_LIBRARY_COLLECTION_IDS: titles.join(',') }
}));
assert.equal(integrated.errors, 0);
assert.deepEqual(integrated.libraryCollection, {
  installed: { ids: titles, focus },
  installedMedia: { ids: titles, focus },
  collection: { ids: titles.slice(20), focus: { sectionIndex: 0, itemIndex: 3 } },
  otherScreen: { ids: titles, focus }
});
console.log('Library tests passed: all 30 installed games and only the 10 remaining games in Your Collection.');
