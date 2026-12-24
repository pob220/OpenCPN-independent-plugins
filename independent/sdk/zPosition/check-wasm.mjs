import {readFileSync} from 'node:fs';
import {execFileSync} from 'node:child_process';
import assert from 'node:assert/strict';
let latitude, longitude;
const {instance} = await WebAssembly.instantiate(readFileSync(process.argv[2]), {
  host: {latitude: () => latitude, longitude: () => longitude}
});
const values = [];
for ([latitude, longitude] of [[53,-3],[0,0],[-90,-180],[90,180]]) {
  const p = instance.exports.locator();
  assert.ok(p);
  values.push(Buffer.from(instance.exports.memory.buffer, p, 6).toString());
}
assert.deepEqual(values, execFileSync(process.argv[3], {encoding:'utf8'}).trim().split('\n'));
latitude = 91;
assert.equal(instance.exports.locator(), 0);
console.log('Native and Wasm position results match', values);
