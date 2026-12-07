const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const source = fs.readFileSync(path.join(__dirname, '../webrtc-manager.js'), 'utf8');
const context = vm.createContext({ console: { log() {}, warn() {}, error() {} }, ArrayBuffer, Uint8Array, Number });
const Manager = vm.runInContext(source + '\nWebRTCManager', context);

function receiver() {
    const events = {}, files = [], progress = [];
    const conn = { peer: 'sender', on(name, handler) { events[name] = handler; } };
    const manager = new Manager(file => files.push(file), () => {}, () => {}, () => {}, () => {}, () => {}, item => progress.push(item));
    manager.setupDataChannel(conn);
    return { send: item => events.data(item), files, progress };
}

test('receives PeerJS ArrayBuffer chunks without corrupting bytes', () => {
    const r = receiver();
    r.send({ type: 'file-start', fileName: '楽譜.pdf', fileType: 'application/pdf', totalSize: 5 });
    r.send({ type: 'file-chunk', chunk: Uint8Array.from([0, 1, 127]).buffer });
    const source = Uint8Array.from([9, 128, 255, 9]);
    r.send({ type: 'file-chunk', chunk: source.subarray(1, 3) });
    r.send({ type: 'file-end' });
    assert.equal(r.files.length, 1);
    assert.deepEqual([...r.files[0].data], [0, 1, 127, 128, 255]);
    assert.equal(r.files[0].fileName, '楽譜.pdf');
    assert.equal(r.progress.at(-1).received, 5);
});

test('does not deliver truncated, oversized or invalid transfers', () => {
    for (const chunks of [[new Uint8Array([1])], [new Uint8Array([1, 2, 3])], [null]]) {
        const r = receiver();
        r.send({ type: 'file-start', fileName: 'x.pdf', fileType: 'application/pdf', totalSize: 2 });
        for (const chunk of chunks) r.send({ type: 'file-chunk', chunk });
        r.send({ type: 'file-end' });
        assert.equal(r.files.length, 0);
        assert.ok(r.progress.some(item => item.error));
    }
    const r = receiver();
    r.send({ type: 'file-start', fileName: 'x.pdf', fileType: 'application/pdf', totalSize: 128 * 1024 * 1024 + 1 });
    assert.equal(r.files.length, 0);
    assert.ok(r.progress.some(item => item.error));
    const largeChunk = receiver();
    largeChunk.send({ type: 'file-start', fileName: 'x.pdf', fileType: 'application/pdf', totalSize: 70000 });
    largeChunk.send({ type: 'file-chunk', chunk: new Uint8Array(65537).buffer });
    assert.equal(largeChunk.files.length, 0);
    assert.ok(largeChunk.progress.some(item => item.error));
});

test('legacy single-message ArrayBuffer is converted to bytes', () => {
    const r = receiver();
    r.send({ type: 'file', fileName: 'x.pdf', fileType: 'application/pdf', data: Uint8Array.from([4, 5]).buffer });
    assert.deepEqual([...r.files[0].data], [4, 5]);
    assert.equal(r.progress.at(-1).received, 2);
    r.send({ type: 'file', fileName: 'old.pdf', fileType: 'application/pdf', data: [7, 8] });
    assert.deepEqual([...r.files[1].data], [7, 8]);
    r.send({ type: 'file', fileName: 'bad.pdf', fileType: 'application/pdf', data: [300] });
    assert.equal(r.files.length, 2);
});
