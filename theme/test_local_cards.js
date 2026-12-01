const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const source = fs.readFileSync(path.join(__dirname, 'theme.js'), 'utf8');

function controlCenter(enabled, managerFirst, plain = false) {
  const context = vm.createContext({
    __themeApp: 'cc', __ztLocalCards: enabled, __ztDiagPlain: plain,
    console: { log() {} }, setTimeout() {}, managerFirst,
  });
  vm.runInContext(source, context);
  return vm.runInContext(`
    function Manager() {
      this.start = (query, callbacks) => ({ query, callbacks });
    }
    function require() {}
    require.m = {
      100: function () {},
      2044: function (module) { module.exports.default = Manager; },
    };
    function run(id) {
      var module = { i: id, exports: {} };
      require.m[id].call(module.exports, module, module.exports, require);
      return module.exports.default;
    }
    if (!managerFirst) run(100);
    var instance = new (run(2044))();
    var query = { npTitleId: 'PPSA08560_00', isOffline: false, userId: 23 };
    var callbacks = { onUpdate() {} };
    var result = instance.start(query, callbacks);
    var offline = { npTitleId: query.npTitleId, isOffline: true, userId: 24 };
    ({
      local: result.query.isOffline,
      sameQuery: result.query === query,
      sameUser: result.query.userId === query.userId,
      sameCallbacks: result.callbacks === callbacks,
      unchanged: query.isOffline === false,
      offlineUnchanged: instance.start(offline, callbacks).query === offline,
      managerInstance: instance instanceof Manager,
    });`, context);
}

for (const managerFirst of [true, false]) {
  for (const [enabled, plain] of [[true, false], [false, false], [true, true]]) {
    const result = controlCenter(enabled, managerFirst, plain);
    assert.equal(result.local, enabled && !plain);
    assert.equal(result.sameQuery, !result.local);
    for (const key of ['sameUser', 'sameCallbacks', 'unchanged', 'offlineUnchanged', 'managerInstance'])
      assert.equal(result[key], true, key);
  }
}

const hookStart = source.indexOf('  function useLocalHubCards(');
const hookEnd = source.indexOf('  function afterModule(', hookStart);
assert(hookStart >= 0 && hookEnd > hookStart);
const hubHook = new Function('APP', 'LOCAL_CARDS', 'PLAIN',
  source.slice(hookStart, hookEnd) + '\nreturn useLocalHubCards;');
const styleStart = source.indexOf('  var SECTIONS = [');
const styleEnd = source.indexOf('  /* diagnostics: which hub layer', styleStart);
assert(styleStart >= 0 && styleEnd > styleStart);
const hiddenSection = new Function('APP', 'LOCAL_CARDS', 'THEME', 'fromLibrary',
  source.slice(styleStart, styleEnd) + '\nreturn hiddenSection;');

const query = { metaUalType: 'GAME_HUB_SUGGESTIONS', npTitleId: 'PPSA08560_00', accountId: 'current' };
const options = { isOffline: false };
const fetchMetaUal = (request, settings) => ({ request, settings });
for (const [app, enabled, plain, id, local] of [
  ['hub', true, false, 1650, true], ['hub', false, false, 1650, false],
  ['hub', true, true, 1650, false], ['home', true, false, 1650, false],
  ['hub', true, false, 1651, false],
]) {
  const exports = { fetchMetaUal };
  const hook = hubHook(app, enabled, plain);
  hook(exports, id);
  const wrapped = exports.fetchMetaUal;
  hook(exports, id);
  assert.equal(exports.fetchMetaUal, wrapped);
  const result = exports.fetchMetaUal(query, options);
  assert.equal(result.request.accountId, local ? 'me' : 'current');
  assert.equal(result.settings.isOffline, local);
  assert.equal(query.accountId, 'current');
  assert.equal(options.isOffline, false);
  const other = { ...query, metaUalType: 'OTHER' };
  assert.equal(exports.fetchMetaUal(other, options).request, other);
  const offline = { isOffline: true };
  assert.equal(exports.fetchMetaUal(query, offline).settings, offline);
}

const theme = { hideHubStore: true };
const local = hiddenSection('hub', true, theme, () => false);
const original = hiddenSection('hub', false, theme, () => false);
assert.equal(local('game-plan-section'), null);
assert.equal(local('addons-section'), 'hub store');
assert.equal(original('game-plan-section'), 'hub store');
theme.hideActivities = true;
assert.equal(local('game-plan-section'), 'activities');
theme.hideActivities = false;
theme.hideHubIds = 'game-plan-*';
assert.equal(local('game-plan-section'), 'hub: game-plan-*');

console.log('Local Control Center and Game Hub cards: OK');
