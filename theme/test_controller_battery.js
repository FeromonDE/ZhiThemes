const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');

const source = fs.readFileSync(path.join(__dirname, 'theme.js'), 'utf8');
const start = source.indexOf('  var padLogs = 0;');
const end = source.indexOf('  function padFill(', start);
assert(start >= 0 && end > start, 'controller helpers found');

let battery;
const peripheralModule = {
  GetUserAssignedPeripheralInfoList({ userId }) {
    assert.equal(userId, 7);
    return { results: [
      { type: 'microphone', battery: { value: 100 } },
      { type: 'controller', battery }
    ] };
  }
};
const state = {
  done: {},
  homeUserId: 7,
  rn: { NativeModules: { VshNMSystemShellUIPeripheralModule: peripheralModule } }
};
const { padRead, padBatteryIcon } = new Function('T', 'log', 'done',
  source.slice(start, end) + '\nreturn { padRead, padBatteryIcon };'
)(state, () => {}, () => {});

function read(sample) {
  battery = sample;
  let result;
  padRead(value => { result = value; });
  return result;
}

// ShellUI reports battery.value = 5 in the trace that displayed 50%.
for (const value of [0, 1, 5, 10, 11, 50, 85, 100])
  assert.equal(read({ state: 'batteryPowered', value }).pct, value);
assert.equal(padBatteryIcon(read({ state: 'batteryPowered', value: 5 })), 'battery_empty');
assert.equal(read({ state: 'charging', value: 5 }).charging, true);
assert.equal(read({ state: 'charged' }).pct, 100);
assert.equal(read({ state: 'batteryPowered', value: 255 }).pct, null);
console.log('Controller battery tests passed: low charge, charging, full and unavailable readings.');
