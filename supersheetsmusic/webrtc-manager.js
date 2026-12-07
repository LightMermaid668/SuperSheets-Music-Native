/**
 * WebRTC マルチデバイス接続管理
 * PeerJS を使用した簡潔なP2P接続実装
 */

class WebRTCManager {
    constructor(onFileReceived, onPageChange, onDeviceConnected, onDeviceDisconnected, onViewSync, onConnectionOrderNotified, onFileProgress) {
        this.peer = null;
        this.connections = new Map(); // 接続デバイスのマッピング {peerId: DataConnection}
        this.myPeerId = null;
        this.isHost = false; // ホストデバイスかゲストデバイスか
        this.hostPeerId = null;
        
        // コールバック
        this.onFileReceived = onFileReceived;
        this.onPageChange = onPageChange;
        this.onDeviceConnected = onDeviceConnected;
        this.onDeviceDisconnected = onDeviceDisconnected;
        this.onViewSync = onViewSync;
        this.onConnectionOrderNotified = onConnectionOrderNotified;
        this.onFileProgress = onFileProgress;
        
        console.log('WebRTCManager initialized');
    }

    /**
     * PeerJSの初期化
     */
    async initializePeer() {
        return new Promise((resolve, reject) => {
            if (typeof Peer === 'undefined') {
                console.error('PeerJS is not loaded');
                reject(new Error('PeerJS library not loaded'));
                return;
            }

            this.peer = new Peer({
                secure: true,
                debug: 2,
                config: {
                    iceServers: [
                        { urls: 'stun:stun.l.google.com:19302' },
                        { urls: 'stun:stun1.l.google.com:19302' },
                        { urls: 'stun:stun2.l.google.com:19302' },
                        { urls: 'stun:stun3.l.google.com:19302' },
                        { urls: 'stun:stun4.l.google.com:19302' },
                        {
                            urls: [
                                'turn:free.expressturn.com:3478?transport=udp',
                                'turn:free.expressturn.com:3478?transport=tcp'
                            ],
                            username: '000000002098430051',
                            credential: '+vC4GxdKeiLAVE+KQ9SlysjF57Y='
                        }
                    ],
                    iceCandidatePoolSize: 2,
                    iceTransportPolicy: 'all'
                }
            });

            this.peer.on('open', (id) => {
                this.myPeerId = id;
                console.log('🔗 My Peer ID:', id);
                resolve(id);
            });

            this.peer.on('error', (err) => {
                console.error('❌ Peer error:', err);
                reject(err);
            });

            this.peer.on('connection', (conn) => {
                console.log('📞 Incoming connection from:', conn.peer);
                this.handleIncomingConnection(conn);
            });

            this.peer.on('disconnected', () => {
                console.log('⚠️ Peer disconnected - attempting reconnect...');
                if (this.peer && !this.peer.destroyed) {
                    this.peer.reconnect();
                }
            });

            setTimeout(() => {
                if (this.peer._pc) {
                    console.log('📡 ICE connection state:', this.peer._pc.iceConnectionState);
                    console.log('📡 ICE gathering state:', this.peer._pc.iceGatheringState);
                }
            }, 3000);
        });
    }

    /**
     * ホストモード：接続を待機
     */
    async startAsHost() {
        console.log('🏠 Starting as HOST');
        this.isHost = true;
        await this.initializePeer();
        return this.myPeerId;
    }

    /**
     * ゲストモード：ホストに接続
     */
    async connectToHost(hostPeerId) {
        console.log('📱 [WebRTC] Connecting to HOST:', hostPeerId);
        this.isHost = false;
        this.hostPeerId = hostPeerId;
        
        console.log('📱 [WebRTC] Initializing Peer...');
        await this.initializePeer();
        console.log('📱 [WebRTC] My Peer ID:', this.myPeerId);
        
        return new Promise((resolve, reject) => {
            console.log('📱 [WebRTC] Creating connection to host...');
            const conn = this.peer.connect(hostPeerId, { reliable: true });
            
            console.log('📱 [WebRTC] Connection object created, waiting for open event...');
            
            const openHandler = () => {
                console.log('✅ [WebRTC] Connected to host successfully');
                this.connections.set(hostPeerId, conn);
                this.setupDataChannel(conn);
                this.onDeviceConnected(hostPeerId);
                
                // イベントリスナーのクリーンアップ（PeerJSは off() メソッドを使用）
                conn.off('open', openHandler);
                conn.off('error', errorHandler);
                
                resolve(conn);
            };
            
            const errorHandler = (err) => {
                console.error('❌ [WebRTC] Connection error:', err);
                conn.off('open', openHandler);
                conn.off('error', errorHandler);
                reject(err);
            };
            
            conn.on('open', openHandler);
            conn.on('error', errorHandler);
            
            // デバッグ：ICE候補情報の表示
            if (this.peer._pc) {
                console.log('📱 [WebRTC] ICE connection state:', this.peer._pc.iceConnectionState);
            }
        });
    }

    /**
     * 受信した接続を処理
     */
    handleIncomingConnection(conn) {
        conn.on('open', () => {
            console.log('✅ Data channel opened with:', conn.peer);
            this.connections.set(conn.peer, conn);
            this.setupDataChannel(conn);
            this.onDeviceConnected(conn.peer);
        });

        conn.on('error', (err) => {
            console.error('❌ Data channel error:', err);
        });

        conn.on('close', () => {
            console.log('🔌 Connection closed with:', conn.peer);
            this.connections.delete(conn.peer);
            this.onDeviceDisconnected(conn.peer);
        });
    }

    /**
     * データチャネルのセットアップ
     */
    setupDataChannel(conn) {
        console.log('📡 [WebRTC] Setting up data channel with:', conn.peer);
        
        // ファイル受信用の状態管理
        let fileReceiveState = {
            isReceiving: false,
            chunks: [],
            totalSize: 0,
            receivedSize: 0,
            fileName: '',
            fileType: ''
        };
        const maxFileBytes = 128 * 1024 * 1024;
        const bytesOf = (value, limit = maxFileBytes) => {
            if (value instanceof ArrayBuffer && value.byteLength <= limit) return new Uint8Array(value);
            if (ArrayBuffer.isView(value) && value.byteLength <= limit) return new Uint8Array(value.buffer, value.byteOffset, value.byteLength);
            if (Array.isArray(value) && value.length <= limit && value.every(byte => Number.isInteger(byte) && byte >= 0 && byte <= 255)) return Uint8Array.from(value);
            return null;
        };
        const abortTransfer = () => {
            fileReceiveState.isReceiving = false;
            fileReceiveState.chunks = [];
            console.warn('Invalid or incomplete file transfer');
            if (this.onFileProgress) this.onFileProgress({ error: '楽譜を正しく受信できませんでした。もう一度接続して送信してください。' });
        };
        
        conn.on('data', (data) => {
            if (!data || typeof data !== 'object') return;
            console.log('📥 [WebRTC] Received data from', conn.peer, '- Type:', data.type);
            
            if (data.type === 'file-start') {
                if (!Number.isSafeInteger(data.totalSize) || data.totalSize <= 0 || data.totalSize > maxFileBytes || typeof data.fileName !== 'string' || typeof data.fileType !== 'string') {
                    abortTransfer();
                    return;
                }
                console.log('📥 [WebRTC] File transfer start:', data.fileName, 'Total size:', data.totalSize);
                fileReceiveState = {
                    isReceiving: true,
                    chunks: [],
                    totalSize: data.totalSize,
                    receivedSize: 0,
                    fileName: data.fileName,
                    fileType: data.fileType
                };
                // 転送開始を通知
                if (this.onFileProgress) {
                    this.onFileProgress({ fileName: data.fileName, received: 0, total: data.totalSize });
                }
            } else if (data.type === 'file-chunk') {
                if (fileReceiveState.isReceiving) {
                    const chunk = bytesOf(data.chunk, 64 * 1024);
                    if (!chunk || chunk.byteLength === 0 || chunk.byteLength > 64 * 1024 || chunk.byteLength > fileReceiveState.totalSize - fileReceiveState.receivedSize) {
                        abortTransfer();
                        return;
                    }
                    fileReceiveState.chunks.push(chunk);
                    fileReceiveState.receivedSize += chunk.byteLength;
                    console.log('📥 [WebRTC] Chunk received:', fileReceiveState.receivedSize, '/', fileReceiveState.totalSize);
                    // 進捗を通知
                    if (this.onFileProgress) {
                        this.onFileProgress({
                            fileName: fileReceiveState.fileName,
                            received: fileReceiveState.receivedSize,
                            total: fileReceiveState.totalSize
                        });
                    }
                }
            } else if (data.type === 'file-end') {
                if (fileReceiveState.isReceiving) {
                    if (fileReceiveState.receivedSize !== fileReceiveState.totalSize) {
                        abortTransfer();
                        return;
                    }
                    console.log('📥 [WebRTC] File transfer complete. Assembling chunks...');
                    // チャンクを結合
                    const fileData = new Uint8Array(fileReceiveState.totalSize);
                    let offset = 0;
                    for (const chunk of fileReceiveState.chunks) {
                        fileData.set(chunk, offset);
                        offset += chunk.length;
                    }
                    
                    // ファイル受信完了を通知
                    this.onFileReceived({
                        type: 'file',
                        fileName: fileReceiveState.fileName,
                        fileType: fileReceiveState.fileType,
                        data: fileData
                    });
                    
                    fileReceiveState.isReceiving = false;
                    fileReceiveState.chunks = [];
                }
            } else if (data.type === 'file') {
                const fileData = bytesOf(data.data);
                if (!fileData || fileData.byteLength === 0 || fileData.byteLength > maxFileBytes) { abortTransfer(); return; }
                console.log('📥 [WebRTC] File data received (legacy single message):', data.fileName, 'Size:', data.data?.length);
                // レガシー: 古いシングルメッセージ形式でも対応
                if (this.onFileProgress) {
                    this.onFileProgress({ fileName: data.fileName, received: fileData.byteLength, total: fileData.byteLength });
                }
                this.onFileReceived({ ...data, data: fileData });
            } else if (data.type === 'page-change') {
                console.log('📄 [WebRTC] Page change received:', data.pageIndex);
                this.onPageChange({ ...data, fromPeerId: conn.peer });
            } else if (data.type === 'page-change-from-guest') {
                console.log('📄 [WebRTC] Page change from guest received:', data.pageIndex, 'from:', conn.peer);
                this.onPageChange({ ...data, fromPeerId: conn.peer });
            } else if (data.type === 'view-sync') {
                console.log('📡 [WebRTC] View sync received:', 'Page:', data.pageIndex, 'ScrollY:', data.scrollY);
                if (this.onViewSync) {
                    this.onViewSync({ ...data, fromPeerId: conn.peer });
                }
            } else if (data.type === 'view-sync-from-guest') {
                console.log('📡 [WebRTC] View sync from guest received - Page:', data.pageIndex, 'ScrollY:', data.scrollY, 'from:', conn.peer);
                if (this.onViewSync) {
                    this.onViewSync({ ...data, fromPeerId: conn.peer });
                }
            } else if (data.type === 'connection-order') {
                console.log('📊 [WebRTC] Connection order received:', data.order);
                if (this.onConnectionOrderNotified) {
                    this.onConnectionOrderNotified(data.order);
                }
            }
        });
        
        conn.on('error', (err) => {
            console.error('❌ [WebRTC] Data channel error:', err);
        });
    }

    /**
     * ファイルを他のデバイスに送信
     */
    async sendFile(fileData, fileName, fileType) {
        console.log('📤 [WebRTC] Sending file:', fileName, 'Type:', fileType, 'Size:', fileData?.length, 'Connected devices:', this.connections.size);
        
        // ファイルデータをコピーして送信（ArrayBuffer の detach を避ける）
        let dataCopy;
        try {
            if (fileData instanceof Uint8Array) {
                dataCopy = new Uint8Array(Array.from(fileData));
            } else if (fileData instanceof ArrayBuffer) {
                dataCopy = new Uint8Array(new ArrayBuffer(fileData.byteLength));
                new Uint8Array(dataCopy).set(new Uint8Array(fileData));
            } else {
                dataCopy = new Uint8Array(fileData);
            }
            console.log('📤 [WebRTC] Data copy created - Size:', dataCopy.length);
        } catch (err) {
            console.error('❌ [WebRTC] Error creating data copy:', err);
            return;
        }
        
        // チャンクサイズ（64KB）
        const CHUNK_SIZE = 64 * 1024;
        
        let sentCount = 0;
        for (const [peerId, conn] of this.connections) {
            console.log('📤 [WebRTC] Sending file to device:', peerId);
            try {
                // ファイル転送開始を通知
                conn.send({
                    type: 'file-start',
                    fileName: fileName,
                    fileType: fileType,
                    totalSize: dataCopy.length
                });
                
                // チャンクに分割して送信
                for (let i = 0; i < dataCopy.length; i += CHUNK_SIZE) {
                    const chunk = dataCopy.subarray(i, Math.min(i + CHUNK_SIZE, dataCopy.length));
                    conn.send({
                        type: 'file-chunk',
                        chunk: chunk
                    });
                    // サーバーの負荷軽減のため少し待機
                    await new Promise(resolve => setTimeout(resolve, 10));
                }
                
                // ファイル転送終了を通知
                conn.send({
                    type: 'file-end'
                });
                
                sentCount++;
                console.log('✅ [WebRTC] File sent to:', peerId);
            } catch (err) {
                console.error('❌ [WebRTC] Error sending file to', peerId, ':', err);
            }
        }
        
        console.log('📤 [WebRTC] File send complete. Sent to', sentCount, 'device(s)');
    }

    /**
     * ページ変更を他のデバイスに通知
     */
    broadcastPageChange(pageIndex, totalPages, excludePeerId = null) {
        const message = {
            type: 'page-change',
            pageIndex: pageIndex,
            totalPages: totalPages
        };

        for (const [peerId, conn] of this.connections) {
            // 指定されたピアは除外（元の送信者に送り返さないため）
            if (excludePeerId && peerId === excludePeerId) {
                console.log('📤 Skipping page change for sender:', peerId);
                continue;
            }
            console.log('📤 Sending page change to:', peerId);
            conn.send(message);
        }
    }

    /**
     * ホストにページ変更を通知（ゲスト→ホスト）
     */
    sendPageChangeToHost(pageIndex, totalPages) {
        if (!this.hostPeerId || !this.connections.has(this.hostPeerId)) {
            console.log('⚠️ [WebRTC] Not connected to host, cannot send page change');
            return;
        }

        const conn = this.connections.get(this.hostPeerId);
        const message = {
            type: 'page-change-from-guest',
            pageIndex: pageIndex,
            totalPages: totalPages
        };

        console.log('📤 [WebRTC] Sending page change to host:', pageIndex);
        try {
            conn.send(message);
        } catch (err) {
            console.error('❌ [WebRTC] Error sending page change to host:', err);
        }
    }

    /**
     * ホストにビュー同期情報を通知（ゲスト→ホスト）
     */
    sendViewSyncToHost(pageIndex, scrollY, totalPages, isLandscapeMode) {
        if (!this.hostPeerId || !this.connections.has(this.hostPeerId)) {
            console.log('⚠️ [WebRTC] Not connected to host, cannot send view sync');
            return;
        }

        const conn = this.connections.get(this.hostPeerId);
        const message = {
            type: 'view-sync-from-guest',
            pageIndex: pageIndex,
            scrollY: scrollY,
            totalPages: totalPages,
            isLandscapeMode: isLandscapeMode
        };

        console.log('📤 [WebRTC] Sending view sync to host - Page:', pageIndex, 'ScrollY:', scrollY);
        try {
            conn.send(message);
        } catch (err) {
            console.error('❌ [WebRTC] Error sending view sync to host:', err);
        }
    }

    /**
     * ゲストに接続順序を通知（ホスト側用）
     */
    notifyConnectionOrder(peerId, order) {
        if (!this.connections.has(peerId)) {
            console.log('⚠️ [WebRTC] Connection not found for:', peerId);
            return;
        }

        const conn = this.connections.get(peerId);
        const message = {
            type: 'connection-order',
            order: order
        };

        console.log('📤 [WebRTC] Notifying connection order to', peerId, ':', order);
        try {
            conn.send(message);
        } catch (err) {
            console.error('❌ [WebRTC] Error sending connection order to', peerId, ':', err);
        }
    }

    /**
     * 接続数を取得
     */
    getConnectedDeviceCount() {
        return this.connections.size;
    }

    /**
     * 全ての接続を切断
     */
    disconnect() {
        console.log('🔌 Disconnecting all connections');
        for (const [peerId, conn] of this.connections) {
            conn.close();
        }
        this.connections.clear();
        if (this.peer) {
            this.peer.destroy();
            this.peer = null;
        }
    }
}
