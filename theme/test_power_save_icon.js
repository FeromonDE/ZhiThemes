const assert = require('node:assert/strict');
const fs = require('node:fs'), path = require('node:path');
const src = fs.readFileSync(path.join(__dirname, 'theme.js'), 'utf8');
const start = src.indexOf('  function hidePowerSaveIndicator(');
const end = src.indexOf('  function wrapJsx(', start);
assert(start >= 0 && end > start);
const create = new Function('APP', 'PLAIN', 'fromLibrary',
  src.slice(start, end) + '\nreturn hidePowerSaveIndicator;');
for (const app of ['home', 'hub']) {
  const hide = create(app, false, () => false);
  assert(hide({iconId: 'power_save'}));
  assert(hide({icon: 'power_save', focusable: false}));
  for (const props of [null, {}, {iconId: 'ps5'}, {iconId: 'power'}, {iconId: 'trophy'},
    {iconId: 'power_save_other'}, {lowEnergyModeIconId: 'power_save', children: 'Game name'},
    {iconId: 'power_save', focusable: true}, {icon: 'power_save', onPress() {}},
    {iconId: 'power_save', isFocusable: true}, {iconId: 'power_save', onClick() {}},
    {iconId: 'power_save', onSelect() {}}, {iconId: 'power_save', onActivate() {}}]) {
    assert(!hide(props), 'unrelated and interactive elements stay visible');
  }
  assert(!create(app, true, () => false)({iconId: 'power_save'}));
}
assert(!create('hub', false, () => true)({iconId: 'power_save'}));
for (const app of ['library', 'media', 'settings', 'trophy', 'cc'])
  assert(!create(app, false, () => false)({iconId: 'power_save'}));
console.log('Power-saver indicator tests passed: only the decorative Home/embedded-hub glyph is hidden.');
