// Loopback-only PeerJS server and a test page using the real Web manager.
const { PeerServer } = require('peer');
const http = require('node:http');
const fs = require('node:fs');
const path = require('node:path');
PeerServer({ host: '127.0.0.1', port: 3967, path: '/' });
const html = `<!doctype html><html><body><div id="state">starting</div>
<script src="/peerjs.js"></script><script src="/webrtc-manager.js"></script><script>
const state = document.querySelector('#state');
let gotPage = false, gotFile = false, replied = false;
const manager = new WebRTCManager(file => {
    const bytes = file.data;
    gotFile = file.fileName === 'native.pdf' && bytes instanceof Uint8Array && bytes.length === 65536 && bytes.every(value => value === 122);
    check();
}, message => {
    gotPage = message.type === 'page-change-from-guest' && message.pageIndex === 3;
    check();
}, () => {
    manager.sendFile(new Uint8Array(65536).fill(97), 'browser.pdf', 'application/pdf');
}, () => {}, () => {}, () => {}, progress => { if (progress.error) state.textContent = 'transfer-error'; });
function check() {
    if (gotPage && gotFile && !replied) {
        replied = true;
        state.textContent = 'received-both';
        manager.broadcastPageChange(4, 12);
    }
}
const peer = new Peer('testhost', { host: '127.0.0.1', port: 3967, path: '/', secure: false, config: { iceServers: [] } });
peer.on('open', () => state.textContent = 'listening');
peer.on('error', error => state.textContent = 'error:' + error.type);
peer.on('connection', connection => manager.handleIncomingConnection(connection));
</script></body></html>`;
const sources = {
    '/peerjs.js': path.join(path.dirname(require.resolve('peerjs')), 'peerjs.min.js'),
    '/webrtc-manager.js': path.resolve(__dirname, '../../supersheetsmusic/webrtc-manager.js')
};
http.createServer((req, res) => {
    if (sources[req.url]) {
        res.setHeader('Content-Type', 'application/javascript');
        fs.createReadStream(sources[req.url]).pipe(res);
    } else { res.setHeader('Content-Type', 'text/html'); res.end(html); }
}).listen(3968, '127.0.0.1', () => console.log('ready'));
