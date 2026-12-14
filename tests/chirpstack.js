const assert = require("node:assert/strict");
const {readFileSync} = require("node:fs");
const {execFileSync} = require("node:child_process");
const source = readFileSync("integrations/chirpstack.js", "utf8");
const decode = new Function(source + "\nreturn decodeUplink;")();
const encoded = execFileSync(".build/survey-test");
assert.equal(encoded.length, 5 * 11);
const frame = i => ({fPort: 10, bytes: Array.from(encoded.subarray(i * 11, (i + 1) * 11))});
assert.deepEqual(decode(frame(0)).data,
    {sequence: 65534, fix: true, latitude: 41.0123456, longitude: -93.0987654});
assert.deepEqual(decode(frame(1)).data,
    {sequence: 65535, fix: true, latitude: -90, longitude: 180});
assert.deepEqual(decode(frame(2)).data, {sequence: 0, fix: false});
assert.deepEqual(decode(frame(3)).data, {sequence: 1, fix: true, latitude: 0, longitude: 0});
const hidden = frame(0);
hidden.bytes[2] = 0;
assert.deepEqual(decode(hidden).data, {sequence: 65534, fix: false});
for (const invalid of [frame(4), null, {fPort: 11, bytes: frame(0).bytes}, {fPort: 10, bytes: []},
                       {fPort: 10, bytes: Array(11).fill(2)}, {fPort: 10, bytes: Array(11).fill(256)}]) {
    const result = decode(invalid);
    assert.ok(result.errors.length && !result.data);
}
console.log("ChirpStack decoded C++ survey frames, signed E7, rollover and fix privacy passed");
