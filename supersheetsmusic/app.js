/**
 * SuperSheets Music - メインアプリケーション
 * 複数デバイスで楽譜を同期表示するWebアプリケーション
 */

class SuperSheetsApp {
    constructor() {
        console.log('🎯🎯🎯 SuperSheetsApp コンストラクタ開始 🎯🎯🎯');
        this.files = [];
        this.currentFileIndex = -1;
        this.currentPageIndex = 0;
        this.totalPages = 0;
        this.zoom = 1;
        this.pdfDoc = null;
        this.renderingTask = null; // レンダリングタスクを追跡
        this.currentFileData = null; // 現在のファイルの生データ（PDF転送用）
        this.currentFileName = ''; // 現在のファイル名
        this.currentFileType = ''; // 現在のファイルタイプ
        this.touchState = {
            startX: 0,
            startY: 0,
            startDistance: 0,
            isMultiTouch: false,
            startZoom: 1,
            gestureStartZoom: 1,
            startTime: 0
        };
        this.menuVisible = false;
        this.menuHideTimer = null; // メニュー自動非表示タイマー
        this.webrtc = null;
        this.webrtcManager = null; // WebRTC接続管理
        this.connectedDevices = []; // 接続デバイス情報
        this.isHost = false; // このデバイスがホストかどうか
        this.hostPeerId = null; // ホストのPeerID
        this.isLandscapeMode = false;
        this.landscapeRenderKey = '';
        this.landscapeRenderToken = 0;
        this.pageCanvases = [];
        this.pageCache = new Map();
        this.preloadTasks = new Map();
        this.lastSyncScrollY = 0; // 最後に同期したスクロール位置
        this.pageOffsetType = 'same'; // 'same' or 'next-single' (デフォルトは同じページ)
        this.connectedGuestOffsets = new Map(); // 接続ゲストのオフセット (peerId -> offsetType)
        this.deferredPrompt = null; // PWAインストールプロンプト
        this.html5QrcodeScanner = null; // QRコードスキャナーインスタンス

        // DOM要素の取得
        this.elements = {
            fileInput: document.getElementById('fileInput'),
            fileSelectBtn: document.getElementById('fileSelectBtn'),
            startScreen: document.getElementById('startScreen'),
            viewerContainer: document.getElementById('viewerContainer'),
            sheetContainer: document.getElementById('sheetContainer'),
            sheetCanvas: document.getElementById('sheetCanvas'),
            pageStack: document.getElementById('pageStack'),
            topMenu: document.getElementById('topMenu'),
            bottomMenu: document.getElementById('bottomMenu'),
            fileName: document.getElementById('fileName'),
            pageIndicator: document.getElementById('pageIndicator'),
            pageSlider: document.getElementById('pageSlider'),
            webrtcDialog: document.getElementById('webrtcDialog'),
            connectionCode: document.getElementById('connectionCode'),
            qrCode: document.getElementById('qrCode'),
            prevBtn: document.getElementById('prevBtn'),
            nextBtn: document.getElementById('nextBtn'),
            zoomInBtn: document.getElementById('zoomInBtn'),
            zoomOutBtn: document.getElementById('zoomOutBtn'),
            fitWidthBtn: document.getElementById('fitWidthBtn'),
            fitPageBtn: document.getElementById('fitPageBtn'),
            connectDeviceBtn: document.getElementById('connectDeviceBtn'),
            connectDeviceTopBtn: document.getElementById('connectDeviceTopBtn'),
            shareQRBtn: document.getElementById('shareQRBtn'),
            shareBtn: document.getElementById('shareBtn'),
            homeBtn: document.getElementById('homeBtn'),
            backBtn: document.getElementById('backBtn'),
            closeWebrtcBtn: document.getElementById('closeWebrtcBtn'),
            connectBtn: document.getElementById('connectBtn'),
            pageOffsetDialog: document.getElementById('pageOffsetDialog'),
            offsetSameBtn: document.getElementById('offsetSameBtn'),
            offsetNextBtn: document.getElementById('offsetNextBtn'),
            closeOffsetDialogBtn: document.getElementById('closeOffsetDialogBtn'),
            pageOffsetBtn: document.getElementById('pageOffsetBtn'),
            loadingSpinner: document.getElementById('loadingSpinner'),
            progressBar: document.getElementById('progressBar'),
            progressFill: document.getElementById('progressFill'),
            progressPercentage: document.getElementById('progressPercentage'),
            recentFiles: document.getElementById('recentFiles'),
            recentFilesList: document.getElementById('recentFilesList'),
            clearRecentBtn: document.getElementById('clearRecentBtn')
        };

        this.init();
        console.log('🎯🎯🎯 SuperSheetsApp コンストラクタ完了 🎯🎯🎯');
    }

    /**
     * ローディングスピナーを表示
     */
    showLoading() {
        if (this.elements.loadingSpinner) {
            this.elements.loadingSpinner.classList.remove('hidden');
        }
    }

    /**
     * ローディングスピナーを非表示
     */
    hideLoading() {
        if (this.elements.loadingSpinner) {
            this.elements.loadingSpinner.classList.add('hidden');
        }
    }

    /**
     * プログレスバーを表示
     */
    showProgress() {
        if (this.elements.progressBar) {
            this.elements.progressBar.classList.remove('hidden');
        }
    }

    /**
     * プログレスバーを非表示
     */
    hideProgress() {
        if (this.elements.progressBar) {
            this.elements.progressBar.classList.add('hidden');
        }
    }

    /**
     * プログレスバーの進捗を更新
     * @param {number} percentage 0-100
     */
    updateProgress(percentage) {
        if (this.elements.progressFill) {
            this.elements.progressFill.style.width = `${Math.min(100, Math.max(0, percentage))}%`;
        }
        if (this.elements.progressPercentage) {
            this.elements.progressPercentage.textContent = `${Math.round(percentage)}%`;
        }
    }

    openDB() {
        return new Promise((resolve, reject) => {
            const request = indexedDB.open('SuperSheetsMusic', 1);
            request.onupgradeneeded = (event) => {
                const db = event.target.result;
                if (!db.objectStoreNames.contains('recentFiles')) {
                    const store = db.createObjectStore('recentFiles', { keyPath: 'name' });
                    store.createIndex('lastOpened', 'lastOpened', { unique: false });
                }
            };
            request.onsuccess = (event) => resolve(event.target.result);
            request.onerror = (event) => reject(event.target.error);
        });
    }

    async saveRecentFile(name, type, data, totalPages) {
        try {
            const db = await this.openDB();
            const tx = db.transaction('recentFiles', 'readwrite');
            const store = tx.objectStore('recentFiles');
            await new Promise((resolve, reject) => {
                const request = store.put({
                    name: name,
                    type: type,
                    data: data.buffer,
                    lastOpened: Date.now(),
                    totalPages: totalPages
                });
                request.onsuccess = () => resolve();
                request.onerror = () => reject(request.error);
            });
            db.close();
        } catch (err) {
            console.error('Failed to save recent file:', err);
        }
    }

    async getRecentFiles() {
        try {
            const db = await this.openDB();
            const tx = db.transaction('recentFiles', 'readonly');
            const store = tx.objectStore('recentFiles');
            const index = store.index('lastOpened');
            const files = await new Promise((resolve, reject) => {
                const request = index.getAll();
                request.onsuccess = () => resolve(request.result || []);
                request.onerror = () => reject(request.error);
            });
            db.close();
            return files.sort((a, b) => b.lastOpened - a.lastOpened).slice(0, 10);
        } catch (err) {
            console.error('Failed to get recent files:', err);
            return [];
        }
    }

    async deleteRecentFile(name) {
        try {
            const db = await this.openDB();
            const tx = db.transaction('recentFiles', 'readwrite');
            const store = tx.objectStore('recentFiles');
            await new Promise((resolve, reject) => {
                const request = store.delete(name);
                request.onsuccess = () => resolve();
                request.onerror = () => reject(request.error);
            });
            db.close();
        } catch (err) {
            console.error('Failed to delete recent file:', err);
        }
    }

    async clearRecentFiles() {
        try {
            const db = await this.openDB();
            const tx = db.transaction('recentFiles', 'readwrite');
            const store = tx.objectStore('recentFiles');
            await new Promise((resolve, reject) => {
                const request = store.clear();
                request.onsuccess = () => resolve();
                request.onerror = () => reject(request.error);
            });
            db.close();
        } catch (err) {
            console.error('Failed to clear recent files:', err);
        }
    }

    async loadRecentFiles() {
        const files = await this.getRecentFiles();
        const list = this.elements.recentFilesList;
        if (!list) return;

        list.innerHTML = '';

        if (files.length === 0) {
            this.elements.recentFiles.classList.add('hidden');
            return;
        }

        this.elements.recentFiles.classList.remove('hidden');

        for (const file of files) {
            const item = document.createElement('div');
            item.className = 'recent-file-item';

            const icon = file.type === 'application/pdf' ? '📄' : '🖼';

            const date = new Date(file.lastOpened);
            const dateStr = `${date.getFullYear()}/${String(date.getMonth() + 1).padStart(2, '0')}/${String(date.getDate()).padStart(2, '0')} ${String(date.getHours()).padStart(2, '0')}:${String(date.getMinutes()).padStart(2, '0')}`;

            item.innerHTML = `
                <div class="recent-file-info">
                    <div class="recent-file-name">${icon} ${this.escapeHtml(file.name)}</div>
                    <div class="recent-file-meta">
                        <span class="recent-file-date">${dateStr}</span>
                        <span class="recent-file-pages">${file.totalPages || 1}ページ</span>
                    </div>
                </div>
                <button class="recent-file-delete" data-name="${this.escapeHtml(file.name)}">✕</button>
            `;

            item.addEventListener('click', (e) => {
                if (e.target.closest('.recent-file-delete')) return;
                this.openRecentFile(file.name);
            });

            item.querySelector('.recent-file-delete').addEventListener('click', async (e) => {
                e.stopPropagation();
                await this.deleteRecentFile(file.name);
                this.loadRecentFiles();
            });

            list.appendChild(item);
        }
    }

    async openRecentFile(name) {
        const files = await this.getRecentFiles();
        const file = files.find(f => f.name === name);
        if (!file || !file.data) return;

        this.clearPageCache();

        if (this.renderingTask) {
            this.renderingTask.cancel();
            this.renderingTask = null;
        }

        const data = new Uint8Array(file.data);
        this.currentFileData = new Uint8Array(data);
        this.currentFileName = file.name;
        this.currentFileType = file.type;
        this.currentFileIndex = 0;
        this.currentPageIndex = 0;
        this.zoom = 1;
        this.pdfDoc = null;
        this.currentFileDisplay = null;

        this.showLoading();

        if (file.type === 'application/pdf') {
            try {
                const pdfData = new Uint8Array(data);
                this.pdfDoc = await pdfjsLib.getDocument({ data: pdfData }).promise;
                this.totalPages = this.pdfDoc.numPages;
                this.showViewer(file.name);
                if (this.webrtcManager && this.isHost) {
                    this.broadcastFileToAllDevices();
                }
            } catch (err) {
                console.error('PDF read error:', err);
                alert('PDFが読み込めません');
                this.hideLoading();
            }
        } else if (['image/jpeg', 'image/png', 'image/gif'].includes(file.type)) {
            const blob = new Blob([data], { type: file.type });
            const reader = new FileReader();
            reader.onload = (e) => {
                this.currentFileDisplay = e.target.result;
                this.totalPages = 1;
                this.showViewer(file.name);
                if (this.webrtcManager && this.isHost) {
                    this.broadcastFileToAllDevices();
                }
            };
            reader.onerror = () => {
                console.error('Image loading failed');
                this.hideLoading();
            };
            reader.readAsDataURL(blob);
        }

        this.saveRecentFile(file.name, file.type, data, this.totalPages || 1);
    }

    escapeHtml(str) {
        const div = document.createElement('div');
        div.textContent = str;
        return div.innerHTML;
    }

    /**
     * アプリケーション初期化
     */
    init() {
        console.log('🚀🚀🚀 init() メソッド開始 🚀🚀🚀');
        
        // URLパラメータをチェックしてゲストモードで接続
        this.checkGuestConnection();
        
        // Service Worker登録
        if ('serviceWorker' in navigator) {
            navigator.serviceWorker.register('/sw.js').catch(err => {
                console.log('Service Worker registration failed:', err);
            });
        }
        
        // PWAインストールプロンプトの処理
        this.setupPWAInstall();

        // イベントリスナー設定
        this.elements.fileInput?.addEventListener('change', e => this.handleFileSelect(e));
        document.getElementById('startFileInput')?.addEventListener('change', e => this.handleFileSelect(e));
        document.getElementById('helpBtn')?.addEventListener('click', () => this.showHelp());
        document.getElementById('installBtn')?.addEventListener('click', () => this.handleInstallClick());
        document.getElementById('scanQRBtn')?.addEventListener('click', () => this.showQRScanner());
        this.elements.clearRecentBtn?.addEventListener('click', async () => {
            await this.clearRecentFiles();
            this.loadRecentFiles();
        });
        this.elements.connectBtn?.addEventListener('click', () => this.showQRDialog());
        this.elements.connectDeviceTopBtn?.addEventListener('click', () => this.showQRDialog());
        this.elements.prevBtn?.addEventListener('click', () => this.previousPage());
        this.elements.nextBtn?.addEventListener('click', () => this.nextPage());
        this.elements.zoomInBtn?.addEventListener('click', () => this.zoomIn());
        this.elements.zoomOutBtn?.addEventListener('click', () => this.zoomOut());
        this.elements.fitWidthBtn?.addEventListener('click', () => this.fitWidth());
        this.elements.fitPageBtn?.addEventListener('click', () => this.fitPage());
        this.elements.connectDeviceBtn?.addEventListener('click', () => this.showQRDialog());
        this.elements.shareQRBtn?.addEventListener('click', () => this.showQRDialog());
        this.elements.homeBtn?.addEventListener('click', () => this.goHome());
        this.elements.backBtn?.addEventListener('click', () => this.goHome());
        this.elements.pageSlider?.addEventListener('change', e => this.goToPage(parseInt(e.target.value) - 1));

        // メニュー表示/非表示ボタン（ポインターイベントのみ対応 - タッチイベント削除）
        // メニュー内のボタンクリック時には toggleMenu は呼ばれない（stopPropagation で防止）
        // 代わりに、メニュー背景クリック時のみ toggleMenu を呼ぶ
        this.elements.topMenu?.addEventListener('click', (e) => {
            // メニュー自体（背景）をクリックした場合のみ закрыть（内部ボタンではない）
            if (e.target === this.elements.topMenu) {
                console.log('🔄 topMenu background clicked - toggling');
                this.toggleMenu();
            }
        });
        this.elements.bottomMenu?.addEventListener('click', (e) => {
            // メニュー自体（背景）をクリックした場合のみ
            if (e.target === this.elements.bottomMenu) {
                console.log('🔄 bottomMenu background clicked - toggling');
                this.toggleMenu();
            }
        });

        // メニュー内のボタンクリック時にイベントバブリングを防止
        // （親のメニュー要素への伝播を阻止）
        const menuButtons = this.elements.topMenu?.querySelectorAll('button, label') || [];
        menuButtons.forEach(btn => {
            btn.addEventListener('click', (e) => {
                console.log('🔘 Menu button clicked - preventing bubble:', e.target);
                e.stopPropagation(); // イベントの伝播を防止
            });
        });
        
        const bottomMenuButtons = this.elements.bottomMenu?.querySelectorAll('button, label') || [];
        bottomMenuButtons.forEach(btn => {
            btn.addEventListener('click', (e) => {
                console.log('🔘 Bottom menu button clicked - preventing bubble:', e.target);
                e.stopPropagation();
            });
        });

        // QRダイアログのクローズボタン
        this.elements.closeWebrtcBtn?.addEventListener('click', () => {
            this.elements.webrtcDialog.classList.add('hidden');
        });

        // QRスキャナーダイアログのボタン
        document.getElementById('closeQRScannerBtn')?.addEventListener('click', () => this.closeQRScanner());
        document.getElementById('stopScanBtn')?.addEventListener('click', () => this.closeQRScanner());

        // QRスキャナーダイアログ外クリックで閉じる
        document.getElementById('qrScannerDialog')?.addEventListener('click', e => {
            if (e.target === document.getElementById('qrScannerDialog')) {
                this.closeQRScanner();
            }
        });

        // 共有ボタン
        this.elements.shareBtn?.addEventListener('click', () => this.handleShare());

        // ダイアログ外クリックで閉じる
        this.elements.webrtcDialog.addEventListener('click', e => {
            if (e.target === this.elements.webrtcDialog) {
                this.elements.webrtcDialog.classList.add('hidden');
            }
        });

        // ページオフセット設定ダイアログのボタン
        this.elements.pageOffsetBtn?.addEventListener('click', () => this.showPageOffsetDialog());
        this.elements.offsetSameBtn?.addEventListener('click', () => this.setPageOffset('same'));
        this.elements.offsetNextBtn?.addEventListener('click', () => this.setPageOffset('next-single'));
        this.elements.closeOffsetDialogBtn?.addEventListener('click', () => {
            this.elements.pageOffsetDialog?.classList.add('hidden');
        });

        // ページオフセット設定ダイアログ外クリックで閉じる
        this.elements.pageOffsetDialog?.addEventListener('click', e => {
            if (e.target === this.elements.pageOffsetDialog) {
                this.elements.pageOffsetDialog.classList.add('hidden');
            }
        });

        // ヘルプダイアログのクローズボタン
        document.getElementById('closeHelpBtn')?.addEventListener('click', () => {
            document.getElementById('helpDialog')?.classList.add('hidden');
        });
        
        document.getElementById('closeHelpOkBtn')?.addEventListener('click', () => {
            document.getElementById('helpDialog')?.classList.add('hidden');
        });

        // ヘルプダイアログ外クリックで閉じる
        document.getElementById('helpDialog')?.addEventListener('click', e => {
            if (e.target === document.getElementById('helpDialog')) {
                document.getElementById('helpDialog').classList.add('hidden');
            }
        });

        // キーボード操作（複数の場所に登録して確実に動作させる）
        // まず、最もシンプルなグローバルリスナーでテスト
        console.log('キーボードイベントリスナーを登録します');
        
        // アロー関数ではなく、thisをバインドしたハンドラーを作成
        const self = this;
        
        const simpleKeyHandler = function(e) {
            console.log('★★★ キーボードイベント検出 ★★★', e.key, 'currentFileIndex:', self.currentFileIndex);
            
            // ファイルが読み込まれていない場合
            if (self.currentFileIndex === -1) {
                console.log('ファイルが読み込まれていません。矢印キーでテスト:', e.key);
                return;
            }
            
            // 入力フィールドの場合はスキップ
            if (e.target.tagName === 'INPUT' || e.target.tagName === 'TEXTAREA') {
                console.log('入力フィールドにフォーカスがあるのでスキップ');
                return;
            }
            
            console.log('キーボード操作を処理します:', e.key);
            
            // 矢印キーの処理
            if (e.key === 'ArrowLeft' || e.key === 'ArrowUp') {
                e.preventDefault();
                e.stopPropagation();
                console.log('前のページへ移動');
                self.previousPage();
            } else if (e.key === 'ArrowRight' || e.key === 'ArrowDown' || e.key === ' ') {
                e.preventDefault();
                e.stopPropagation();
                console.log('次のページへ移動');
                self.nextPage();
            } else if (e.key === 'PageUp') {
                e.preventDefault();
                e.stopPropagation();
                console.log('前のページへ移動 (PageUp)');
                self.previousPage();
            } else if (e.key === 'PageDown') {
                e.preventDefault();
                e.stopPropagation();
                console.log('次のページへ移動 (PageDown)');
                self.nextPage();
            } else if (e.key === 'Home') {
                e.preventDefault();
                e.stopPropagation();
                console.log('最初のページへ');
                self.goToPage(0);
            } else if (e.key === 'End') {
                e.preventDefault();
                e.stopPropagation();
                console.log('最後のページへ');
                self.goToPage(self.totalPages - 1);
            } else if (e.key === '+' || e.key === '=') {
                e.preventDefault();
                e.stopPropagation();
                console.log('ズームイン');
                self.zoomIn();
            } else if (e.key === '-') {
                e.preventDefault();
                e.stopPropagation();
                console.log('ズームアウト');
                self.zoomOut();
            }
        };
        
        // イベントリスナーを1つだけ登録（重複登録を防ぐ）
        document.addEventListener('keydown', simpleKeyHandler, true);
        
        console.log('キーボードイベントリスナーの登録完了');

        // Pointer Events（タッチ、マウス、ペン対応）に統一
        // タッチイベントは削除（重複実行バグ防止）
        this.elements.sheetContainer.addEventListener('pointerdown', e => this.handlePointerDown(e), { passive: false });
        this.elements.sheetContainer.addEventListener('pointermove', e => this.handlePointerMove(e), { passive: false });
        this.elements.sheetContainer.addEventListener('pointerup', e => this.handlePointerUp(e), { passive: false });
        this.elements.sheetContainer.addEventListener('pointercancel', e => this.handlePointerCancel(e), false);
        
        // Safari gesture events（トラックパッドピンチ）
        this.elements.sheetContainer.addEventListener('gesturestart', e => this.handleGestureStart(e), false);
        this.elements.sheetContainer.addEventListener('gesturechange', e => this.handleGestureChange(e), false);
        this.elements.sheetContainer.addEventListener('gestureend', e => this.handleGestureEnd(e), false);

        // スクロール時にビュー状態を同期（横画面モード用）
        this.elements.sheetContainer.addEventListener('scroll', () => this.handleScroll(), { passive: true });

        // マウスホイールでズーム
        document.addEventListener('wheel', e => this.handleWheel(e), { passive: false });

        // キャンバスリサイズ対応
        window.addEventListener('resize', () => this.resizeCanvas());

        // クリック/タップでフォーカス（キーボード操作を確実に有効化）
        this.elements.sheetContainer.addEventListener('pointerdown', () => {
            console.log('pointerdown - フォーカスを設定');
            this.elements.sheetContainer.focus();
        });
        this.elements.sheetContainer.addEventListener('click', () => {
            console.log('click - フォーカスを設定');
            this.elements.sheetContainer.focus();
        });
        this.elements.sheetContainer.addEventListener('mousedown', () => {
            console.log('mousedown - フォーカスを設定');
            this.elements.sheetContainer.focus();
        });

        console.log('SuperSheets initialized');

        this.loadRecentFiles();
        console.log('=== イベントリスナー登録確認 ===');
        console.log('document.addEventListener count:', document.addEventListener ? 'OK' : 'NG');
        console.log('window.addEventListener count:', window.addEventListener ? 'OK' : 'NG');
        console.log('=== 初期化完了。キーボードを押してテストしてください ===');
    }

    /**
     * ファイル選択時の処理
     */
    handleFileSelect(event) {
        const file = event.target.files[0];
        console.log('📂 handleFileSelect called. file:', file);
        if (!file) return;

        // ローディング表示開始
        this.showLoading();

        // 前のレンダリングタスクをキャンセル
        if (this.renderingTask) {
            console.log('Cancelling previous render task');
            this.renderingTask.cancel();
            this.renderingTask = null;
        }

        this.clearPageCache();

        this.currentFileIndex = 0;
        this.currentPageIndex = 0;
        this.zoom = 1;
        this.currentFileName = file.name;
        this.currentFileType = file.type;
        this.currentFileDisplay = null; // 前のイメージクリア
        this.pdfDoc = null; // 前のPDFクリア
        console.log('currentFileIndex set to 0, previous state cleared');

        const reader = new FileReader();
        reader.onload = async (e) => {
            // ArrayBufferをUint8Arrayに変換
            const arrayBuffer = e.target.result;
            const data = new Uint8Array(arrayBuffer);
            
            console.log('📥 File loaded - Name:', file.name, 'Type:', file.type, 'Size:', data.length);
            
            // WebRTC送信用に別のコピーを作成（PDF.jsがArrayBufferをdetachするため）
            this.currentFileData = new Uint8Array(data);
            console.log('📥 currentFileData saved - Length:', this.currentFileData.length, 'Type:', this.currentFileData.constructor.name);
            
            if (file.type === 'application/pdf') {
                console.log('Loading PDF...');
                try {
                    // PDF.js用のコピーを使用
                    const pdfData = new Uint8Array(data);
                    this.pdfDoc = await pdfjsLib.getDocument({ data: pdfData }).promise;
                    this.totalPages = this.pdfDoc.numPages;
                    console.log('✅ PDF loaded. totalPages:', this.totalPages);
                    this.showViewer(file.name);

                    this.saveRecentFile(file.name, file.type, this.currentFileData, this.totalPages);
                    
                    // 接続済みデバイスに新しいファイルを送信
                    if (this.webrtcManager && this.isHost) {
                        console.log('📤 [Host] Broadcasting new file to all connected guests');
                        this.broadcastFileToAllDevices();
                    }
                } catch (err) {
                    console.error('PDF read error:', err);
                    alert('PDFが読み込めません');
                    this.hideLoading();
                }
            } else if (['image/jpeg', 'image/png', 'image/gif'].includes(file.type)) {
                console.log('Loading image...');
                this.pdfDoc = null;
                this.totalPages = 1;
                this.currentFileDisplay = e.target.result;
                console.log('✅ Image loaded');
                this.showViewer(file.name);

                this.saveRecentFile(file.name, file.type, this.currentFileData, this.totalPages);
                
                // 接続済みデバイスに新しいファイルを送信
                if (this.webrtcManager && this.isHost) {
                    console.log('📤 [Host] Broadcasting new file to all connected guests');
                    this.broadcastFileToAllDevices();
                }
            } else {
                alert('対応していないファイル形式です');
                this.hideLoading();
            }
        };
        reader.readAsArrayBuffer(file);
    }

    /**
     * ビューアを表示
     */
    showViewer(fileName) {
        console.log('showViewer called. fileName:', fileName);
        this.elements.startScreen.classList.add('hidden');
        this.elements.viewerContainer.classList.remove('hidden');
        this.elements.fileName.textContent = fileName || '';
        this.updatePageIndicator();
        this.updatePageSlider();
        this.menuVisible = false;
        this.updateMenuVisibility();
        this.updateLayoutMode();
        this.resizeCanvas();
        this.elements.sheetContainer.focus();

        
        console.log('currentFileIndex:', this.currentFileIndex, 'currentPageIndex:', this.currentPageIndex, 'totalPages:', this.totalPages);
    }

    /**
     * ホームに戻る
     */
    goHome() {
        console.log('🏠 Going home - resetting state');
        this.elements.startScreen.classList.remove('hidden');
        this.elements.viewerContainer.classList.add('hidden');
        this.elements.webrtcDialog.classList.add('hidden');
        this.elements.pageOffsetDialog?.classList.add('hidden');
        this.pdfDoc = null;
        this.currentFileIndex = -1;
        this.currentPageIndex = 0;
        this.totalPages = 0;
        this.currentFileDisplay = null;
        this.currentFileData = null;
        this.currentFileName = '';
        this.currentFileType = '';
        this.renderingTask = null;
        this.clearPageCache();
        this.pageCanvases = [];
        this.landscapeRenderKey = '';
        this.landscapeRenderToken = 0;
        
        // ファイル入力のリセット（同じファイルを再度選択できるようにするため）
        if (this.elements.fileInput) {
            this.elements.fileInput.value = '';
        }
        if (document.getElementById('startFileInput')) {
            document.getElementById('startFileInput').value = '';
        }
        
        console.log('✅ State reset complete');
        this.loadRecentFiles();
    }

    /**
     * 使い方を表示
     */
    showHelp() {
        const helpDialog = document.getElementById('helpDialog');
        if (helpDialog) {
            helpDialog.classList.remove('hidden');
        }
    }

    /**
     * Cookie操作: ページオフセット設定を保存
     */
    savePageOffsetCookie(offsetType) {
        const expires = new Date();
        expires.setTime(expires.getTime() + (365 * 24 * 60 * 60 * 1000)); // 1年間有効
        document.cookie = `pageOffsetType=${offsetType};expires=${expires.toUTCString()};path=/`;
        console.log('💾 Saved pageOffsetType to cookie:', offsetType);
    }

    /**
     * Cookie操作: ページオフセット設定を取得
     */
    getPageOffsetCookie() {
        const name = 'pageOffsetType=';
        const decodedCookie = decodeURIComponent(document.cookie);
        const cookieArray = decodedCookie.split(';');
        for (let cookie of cookieArray) {
            cookie = cookie.trim();
            if (cookie.indexOf(name) === 0) {
                const offsetType = cookie.substring(name.length);
                console.log('🍪 Retrieved pageOffsetType from cookie:', offsetType);
                return offsetType;
            }
        }
        console.log('🍪 No pageOffsetType cookie found');
        return null;
    }

    /**
     * ページオフセットを設定
     */
    setPageOffset(offsetType) {
        console.log('📖 Setting page offset type:', offsetType);
        this.pageOffsetType = offsetType;
        this.savePageOffsetCookie(offsetType);
        this.elements.pageOffsetDialog?.classList.add('hidden');
        
        // 表示ページの再計算
        this.updateDisplayedPage();
    }

    /**
     * PWAインストールの設定
     */
    setupPWAInstall() {
        const installBtn = document.getElementById('installBtn');
        
        // 既にPWAとしてインストールされているかチェック
        const isStandalone = window.matchMedia('(display-mode: standalone)').matches 
            || window.navigator.standalone 
            || document.referrer.includes('android-app://');
        
        if (isStandalone) {
            console.log('✅ Already running as PWA');
            // インストールボタンを表示しない
            if (installBtn) {
                installBtn.classList.add('hidden');
            }
            return;
        }
        
        // beforeinstallpromptイベントをリッスン
        window.addEventListener('beforeinstallprompt', (e) => {
            console.log('📲 beforeinstallprompt event fired');
            // デフォルトのインストールプロンプトを防ぐ
            e.preventDefault();
            // プロンプトを保存
            this.deferredPrompt = e;
            // インストールボタンを表示
            if (installBtn) {
                installBtn.classList.remove('hidden');
            }
        });
        
        // インストール完了時の処理
        window.addEventListener('appinstalled', () => {
            console.log('✅ PWA installed successfully');
            this.deferredPrompt = null;
            if (installBtn) {
                installBtn.classList.add('hidden');
            }
        });
    }

    /**
     * インストールボタンクリック処理
     */
    async handleInstallClick() {
        console.log('📲 Install button clicked');
        
        // デバイスとブラウザを検出
        const isIOS = /iPhone|iPad|iPod/.test(navigator.userAgent) && !window.MSStream;
        const isAndroid = /Android/.test(navigator.userAgent);
        const isSafari = /Safari/.test(navigator.userAgent) && !/Chrome/.test(navigator.userAgent);
        
        if (!this.deferredPrompt) {
            console.log('⚠️ No deferred prompt available - showing manual instructions');
            // beforeinstallpromptがサポートされていない場合（主にiOS Safari）
            this.showInstallDialog(isIOS, isAndroid);
            return;
        }
        
        try {
            // インストールプロンプトを表示
            this.deferredPrompt.prompt();
            
            // ユーザーの選択結果を取得
            const { outcome } = await this.deferredPrompt.userChoice;
            console.log(`👤 User response to install prompt: ${outcome}`);
            
            if (outcome === 'dismissed') {
                // ユーザーがキャンセルした場合、手動インストール手順を表示
                this.showInstallDialog(isIOS, isAndroid);
            }
            
            // プロンプトを一度使ったら破棄
            this.deferredPrompt = null;
            
            // インストールボタンを非表示
            const installBtn = document.getElementById('installBtn');
            if (installBtn && outcome === 'accepted') {
                installBtn.classList.add('hidden');
            }
        } catch (err) {
            console.error('Error showing install prompt:', err);
            // エラーの場合も手動インストール手順を表示
            this.showInstallDialog(isIOS, isAndroid);
        }
    }

    /**
     * インストール手順ダイアログを表示
     */
    showInstallDialog(isIOS, isAndroid) {
        const installDialog = document.getElementById('installDialog');
        const iosInstructions = document.getElementById('iosInstructions');
        const androidInstructions = document.getElementById('androidInstructions');
        const otherInstructions = document.getElementById('otherInstructions');
        const closeBtn = document.getElementById('closeInstallDialogBtn');
        
        if (!installDialog) return;
        
        // すべての手順を非表示
        iosInstructions?.classList.add('hidden');
        androidInstructions?.classList.add('hidden');
        otherInstructions?.classList.add('hidden');
        
        // デバイスに応じた手順を表示
        if (isIOS) {
            iosInstructions?.classList.remove('hidden');
        } else if (isAndroid) {
            androidInstructions?.classList.remove('hidden');
        } else {
            otherInstructions?.classList.remove('hidden');
        }
        
        // ダイアログを表示
        installDialog.classList.remove('hidden');
        
        // 閉じるボタンのイベントリスナー
        if (closeBtn) {
            closeBtn.onclick = () => {
                installDialog.classList.add('hidden');
            };
        }
    }

    /**
     * ページオフセット設定ダイアログを表示
     */
    showPageOffsetDialog() {
        console.log('📋 Showing page offset dialog');
        this.elements.pageOffsetDialog?.classList.remove('hidden');
    }

    /**
     * オフセット計算: このデバイスに表示すべきページインデックスを計算
     */
    getDisplayedPageIndex() {
        if (this.pageOffsetType === 'same') {
            // 同じページを表示
            return Math.min(this.currentPageIndex, this.totalPages - 1);
        } else if (this.pageOffsetType === 'next-single') {
            // 次のページを表示
            return Math.min(this.currentPageIndex + 1, this.totalPages - 1);
        }
        return Math.min(this.currentPageIndex, this.totalPages - 1);
    }

    /**
     * 表示ページを更新
     */
    updateDisplayedPage() {
        if (this.totalPages === 0) return;
        
        const displayPageIndex = this.getDisplayedPageIndex();
        console.log('📖 Display page: index', displayPageIndex, '(received:', this.currentPageIndex, 'offsetType:', this.pageOffsetType, ')');
        
        // UIの表示を更新
        this.updatePageIndicator();
        this.updatePageSlider();
        this.render();
    }

    /**
     * 描画メイン処理
     */
    render() {
        console.log('render called');
        
        // 前のレンダリングタスクをキャンセル
        if (this.renderingTask) {
            console.log('Cancelling previous render task');
            this.renderingTask.cancel();
            this.renderingTask = null;
        }
        
        if (this.isLandscapeMode) {
            this.renderLandscape();
            return;
        }

        const ctx = this.elements.sheetCanvas.getContext('2d');
        if (!ctx) return;

        const bgColor = getComputedStyle(document.documentElement).getPropertyValue('--bg-dark').trim();
        ctx.save();
        ctx.setTransform(1, 0, 0, 1, 0, 0);
        ctx.fillStyle = bgColor;
        ctx.fillRect(0, 0, this.elements.sheetCanvas.width, this.elements.sheetCanvas.height);
        ctx.restore();

        const displayPageIndex = this.getDisplayedPageIndex();

        if (this.pdfDoc) {
            this.renderPDFPage(ctx, displayPageIndex);
        } else if (this.currentFileDisplay) {
            this.renderImage(ctx);
        }
    }

    /**
     * PDFページを描画
     */
    async renderPDFPage(ctx, pageIndex = null) {
        try {
            const actualPageIndex = pageIndex !== null ? pageIndex : this.getDisplayedPageIndex();

            const dpr = Math.min(window.devicePixelRatio || 1, 2);
            const containerWidth = this.elements.sheetContainer.clientWidth;
            const containerHeight = this.elements.sheetContainer.clientHeight;
            const cacheWidth = containerWidth * dpr;
            const cacheHeight = containerHeight * dpr;

            const cached = this.pageCache.get(actualPageIndex);
            if (cached && cached.width === cacheWidth && cached.height === cacheHeight && cached.scale === this.zoom) {
                ctx.save();
                ctx.setTransform(1, 0, 0, 1, 0, 0);
                ctx.drawImage(cached.canvas, 0, 0);
                ctx.restore();
                console.log('Using cached page', actualPageIndex + 1);
                this.hideLoading();
                this.preloadAdjacentPages(actualPageIndex);
                return;
            }

            console.log('renderPDFPage called. pageIndex:', actualPageIndex + 1);
            const page = await this.pdfDoc.getPage(actualPageIndex + 1);

            const pageViewport = page.getViewport({ scale: 1 });
            const fitScale = Math.min(
                containerWidth / pageViewport.width,
                containerHeight / pageViewport.height
            );
            const scale = fitScale * this.zoom;

            const scaledWidth = pageViewport.width * scale;
            const scaledHeight = pageViewport.height * scale;
            const offsetX = (containerWidth - scaledWidth) / 2;
            const offsetY = (containerHeight - scaledHeight) / 2;

            console.log('PDF scale:', scale, 'Container:', containerWidth, 'x', containerHeight, 'Page:', pageViewport.width, 'x', pageViewport.height);

            const viewport = page.getViewport({ scale, offsetX, offsetY });
            const renderContext = {
                canvasContext: ctx,
                viewport: viewport
            };

            console.log('Starting PDF render...');
            this.renderingTask = page.render(renderContext);
            await this.renderingTask.promise;
            this.renderingTask = null;
            console.log('PDF render completed');

            this.cacheRenderedPage(actualPageIndex, cacheWidth, cacheHeight, scale);
            this.hideLoading();
            this.preloadAdjacentPages(actualPageIndex);
        } catch (err) {
            if (err.name === 'RenderingCancelledException') {
                console.log('Rendering was cancelled');
            } else {
                console.error('PDF render error:', err);
                this.hideLoading();
            }
        }
    }

    preloadAdjacentPages(currentPageIndex) {
        if (!this.pdfDoc || this.isLandscapeMode) return;
        this.preloadPage(currentPageIndex + 1);
        this.preloadPage(currentPageIndex - 1);
    }

    async preloadPage(pageIndex) {
        if (!this.pdfDoc) return;
        if (pageIndex < 0 || pageIndex >= this.totalPages) return;
        if (this.preloadTasks.has(pageIndex)) return;

        const dpr = Math.min(window.devicePixelRatio || 1, 2);
        const containerWidth = this.elements.sheetContainer.clientWidth;
        const containerHeight = this.elements.sheetContainer.clientHeight;
        const cacheWidth = containerWidth * dpr;
        const cacheHeight = containerHeight * dpr;

        const cached = this.pageCache.get(pageIndex);
        if (cached && cached.width === cacheWidth && cached.height === cacheHeight && cached.scale === this.zoom) {
            return;
        }

        try {
            const page = await this.pdfDoc.getPage(pageIndex + 1);
            const pageViewport = page.getViewport({ scale: 1 });
            const fitScale = Math.min(
                containerWidth / pageViewport.width,
                containerHeight / pageViewport.height
            );
            const scale = fitScale * this.zoom;

            const scaledWidth = pageViewport.width * scale;
            const scaledHeight = pageViewport.height * scale;
            const offsetX = (containerWidth - scaledWidth) / 2;
            const offsetY = (containerHeight - scaledHeight) / 2;

            const viewport = page.getViewport({ scale, offsetX, offsetY });

            const offCanvas = document.createElement('canvas');
            const offCtx = offCanvas.getContext('2d');
            offCanvas.width = cacheWidth;
            offCanvas.height = cacheHeight;
            offCtx.setTransform(dpr, 0, 0, dpr, 0, 0);

            const renderContext = {
                canvasContext: offCtx,
                viewport: viewport
            };

            const renderTask = page.render(renderContext);
            this.preloadTasks.set(pageIndex, renderTask);
            await renderTask.promise;

            this.pageCache.set(pageIndex, {
                canvas: offCanvas,
                width: cacheWidth,
                height: cacheHeight,
                scale: scale
            });

            while (this.pageCache.size > 10) {
                const oldestKey = this.pageCache.keys().next().value;
                if (oldestKey !== pageIndex) {
                    this.pageCache.delete(oldestKey);
                } else {
                    break;
                }
            }
        } catch (err) {
            if (err.name !== 'RenderingCancelledException') {
                console.error('Preload error for page', pageIndex + 1, ':', err);
            }
        } finally {
            this.preloadTasks.delete(pageIndex);
        }
    }

    cacheRenderedPage(pageIndex, cacheWidth, cacheHeight, scale) {
        const offCanvas = document.createElement('canvas');
        const offCtx = offCanvas.getContext('2d');
        offCanvas.width = cacheWidth;
        offCanvas.height = cacheHeight;
        offCtx.drawImage(this.elements.sheetCanvas, 0, 0);

        this.pageCache.set(pageIndex, {
            canvas: offCanvas,
            width: cacheWidth,
            height: cacheHeight,
            scale: scale
        });

        while (this.pageCache.size > 10) {
            const oldestKey = this.pageCache.keys().next().value;
            if (oldestKey !== pageIndex) {
                this.pageCache.delete(oldestKey);
            } else {
                break;
            }
        }
    }

    clearPageCache() {
        for (const task of this.preloadTasks.values()) {
            try { task.cancel(); } catch (e) {}
        }
        this.preloadTasks.clear();
        this.pageCache.clear();
    }

    /**
     * 画像を描画
     */
    renderImage(ctx) {
        const img = new Image();
        img.onload = () => {
            const scale = Math.min(
                this.elements.sheetCanvas.width / img.width,
                this.elements.sheetCanvas.height / img.height
            ) * this.zoom;

            const width = img.width * scale;
            const height = img.height * scale;
            const x = (this.elements.sheetCanvas.width - width) / 2;
            const y = (this.elements.sheetCanvas.height - height) / 2;

            ctx.drawImage(img, x, y, width, height);
            this.hideLoading();
        };
        img.onerror = () => {
            console.error('Image loading failed');
            this.hideLoading();
        };
        img.src = this.currentFileDisplay;
    }

    /**
     * キャンバスサイズ設定
     */
    resizeCanvas() {
        this.updateLayoutMode();
        // iPadなどの高解像度デバイスでも適切に表示されるよう、DPRを最大2に制限
        const dpr = Math.min(window.devicePixelRatio || 1, 2);
        const containerWidth = this.elements.sheetContainer.clientWidth;
        const containerHeight = this.elements.sheetContainer.clientHeight;
        
        console.log('resizeCanvas - Container:', containerWidth, 'x', containerHeight, 'DPR:', dpr);
        
        this.elements.sheetCanvas.width = containerWidth * dpr;
        this.elements.sheetCanvas.height = containerHeight * dpr;
        
        // コンテキストをDPRでスケーリング
        const ctx = this.elements.sheetCanvas.getContext('2d');
        if (ctx) {
            ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
        }
        
        this.render();
    }

    /**
     * 前のページへ
     */
    previousPage() {
        console.log('⬅️ previousPage called. currentPageIndex:', this.currentPageIndex, 'totalPages:', this.totalPages, 'connectedDevices:', this.connectedDevices.length);
        
        // 接続デバイス数が2台以上の場合は2ページめくる、それ以外は1ページ
        const pagesToTurn = this.connectedDevices.length >= 2 ? 2 : 1;
        console.log('📄 Pages to turn:', pagesToTurn, '(connected devices:', this.connectedDevices.length + ')');
        
        if (this.currentPageIndex > 0) {
            // ページインデックスが0未満にならないように調整
            this.goToPage(Math.max(0, this.currentPageIndex - pagesToTurn));
        } else {
            console.log('既に最初のページです');
        }
    }

    /**
     * 次のページへ
     */
    nextPage() {
        console.log('➡️ nextPage called. currentPageIndex:', this.currentPageIndex, 'totalPages:', this.totalPages, 'connectedDevices:', this.connectedDevices.length);
        
        // 接続デバイス数が2台以上の場合は2ページめくる、それ以外は1ページ
        const pagesToTurn = this.connectedDevices.length >= 2 ? 2 : 1;
        console.log('📄 Pages to turn:', pagesToTurn, '(connected devices:', this.connectedDevices.length + ')');
        
        if (this.currentPageIndex < this.totalPages - 1) {
            // ページインデックスが最大値を超えないように調整
            this.goToPage(Math.min(this.totalPages - 1, this.currentPageIndex + pagesToTurn));
        } else {
            console.log('既に最後のページです');
        }
    }

    /**
     * 指定ページへ移動
     */
    goToPage(pageIndex) {
        console.log('🔵 goToPage called. pageIndex:', pageIndex, 'totalPages:', this.totalPages, 'connectedDevices:', this.connectedDevices.length);
        this.currentPageIndex = Math.max(0, Math.min(pageIndex, this.totalPages - 1));
        console.log('✅ ページ移動完了. currentPageIndex:', this.currentPageIndex);
        this.updatePageIndicator();
        this.updatePageSlider();
        this.render();
        
        // ページ移動後もフォーカスを維持
        this.elements.sheetContainer.focus();
        
        // 接続されたデバイスにページ変更を通知（デバイスが実際に接続されている場合のみ）
        console.log('📊 WebRTC check - webrtcManager:', !!this.webrtcManager, 'connectedDevices.length:', this.connectedDevices.length);
        if (this.webrtcManager && this.connectedDevices.length > 0) {
            console.log('📤 Sending page change to connected devices');
            if (this.isHost) {
                // ホストの場合：全ゲストに「表示すべきページ」を送信（ゲストはこれをそのまま表示）
                if (this.isLandscapeMode) {
                    const scrollY = this.elements.sheetContainer.scrollTop;
                    this.broadcastViewSync(this.currentPageIndex, scrollY, this.totalPages);
                } else {
                    // ホストの表示ページ（currentPageIndex）を送信
                    this.webrtcManager.broadcastPageChange(this.currentPageIndex, this.totalPages);
                }
            } else {
                // ゲストの場合：ホストに送信（ホストから返信されたページ変更を受け取る）
                console.log('📤 [Guest] Sending page change to host - currentPageIndex:', this.currentPageIndex);
                this.webrtcManager.sendPageChangeToHost(this.currentPageIndex, this.totalPages);
            }
        } else {
            console.log('🚫 No connected devices - skipping WebRTC broadcast');
        }
    }

    /**
     * ビュー状態（ページ+スクロール位置）をブロードキャスト
     */
    broadcastViewSync(pageIndex, scrollY, totalPages) {
        if (!this.webrtcManager) return;
        
        this.lastSyncScrollY = scrollY;
        
        // スクロール位置情報を送信
        const message = {
            type: 'view-sync',
            pageIndex: pageIndex,
            scrollY: scrollY,
            totalPages: totalPages,
            isLandscapeMode: this.isLandscapeMode
        };
        
        console.log('📡 [Host] Broadcasting view sync - Page:', pageIndex, 'ScrollY:', scrollY, 'Landscape:', this.isLandscapeMode);
        
        // WebRTCManagerにカスタムメッセージを送信
        for (const [peerId, conn] of this.webrtcManager.connections) {
            try {
                conn.send(message);
            } catch (err) {
                console.error('❌ Error sending view sync to', peerId, ':', err);
            }
        }
    }

    /**
     * ビュー状態をブロードキャスト（指定ピアを除く）
     */
    broadcastViewSyncExcept(pageIndex, scrollY, totalPages, excludePeerId) {
        if (!this.webrtcManager) return;
        
        this.lastSyncScrollY = scrollY;
        
        const message = {
            type: 'view-sync',
            pageIndex: pageIndex,
            scrollY: scrollY,
            totalPages: totalPages,
            isLandscapeMode: this.isLandscapeMode
        };
        
        console.log('📡 [Host] Broadcasting view sync (except', excludePeerId, ') - Page:', pageIndex, 'ScrollY:', scrollY);
        
        for (const [peerId, conn] of this.webrtcManager.connections) {
            if (peerId === excludePeerId) {
                console.log('📡 Skipping view sync for sender:', peerId);
                continue;
            }
            try {
                conn.send(message);
            } catch (err) {
                console.error('❌ Error sending view sync to', peerId, ':', err);
            }
        }
    }

    updatePageIndicator() {
        const displayPageIndex = this.getDisplayedPageIndex();
        this.elements.pageIndicator.textContent = `${displayPageIndex + 1} / ${this.totalPages}`;
    }

    /**
     * ページスライダーを更新
     */
    updatePageSlider() {
        this.elements.pageSlider.max = this.totalPages;
        const displayPageIndex = this.getDisplayedPageIndex();
        this.elements.pageSlider.value = displayPageIndex + 1;
    }

    /**
     * ズームイン
     */
    zoomIn() {
        this.zoom = Math.min(this.zoom + 0.2, 3);
        this.render();
    }

    /**
     * ズームアウト
     */
    zoomOut() {
        this.zoom = Math.max(this.zoom - 0.2, 0.5);
        this.render();
    }

    /**
     * 幅に合わせる
     */
    fitWidth() {
        this.zoom = 1;
        this.render();
    }

    /**
     * ページ全体を表示
     */
    fitPage() {
        this.zoom = 1;
        this.render();
    }

    /**
     * URLパラメータをチェックしてゲストモードで接続
     */
    checkGuestConnection() {
        const currentUrl = window.location.href;
        console.log('🔍 [Guest] Full URL:', currentUrl);
        
        const urlParams = new URLSearchParams(window.location.search);
        console.log('🔍 [Guest] URLParams keys:', Array.from(urlParams.keys()));
        
        for (const [key, value] of urlParams) {
            console.log(`🔍 [Guest] Param: ${key} = ${value}`);
        }
        
        const hostId = urlParams.get('host');
        console.log('🔍 [Guest] Extracted hostId:', hostId);
        console.log('🔍 [Guest] hostId type:', typeof hostId, 'length:', hostId?.length);
        
        // hostIdから最初の36文字（UUID）を抽出（UUIDは36文字固定）
        if (hostId && hostId.length > 36) {
            const cleanHostId = hostId.substring(0, 36);
            console.log('⚠️ [Guest] hostId was too long. Cleaned from:', hostId);
            console.log('⚠️ [Guest] Cleaned hostId:', cleanHostId);
            
            if (cleanHostId.match(/^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/i)) {
                this.isHost = false;
                this.hostPeerId = cleanHostId;
                this.connectAsGuest(cleanHostId);
            } else {
                console.error('❌ Invalid UUID format after cleaning:', cleanHostId);
            }
            return;
        }
        
        if (hostId) {
            console.log('🔗 [Guest] Guest mode detected. Connecting to host:', hostId);
            this.isHost = false;
            this.hostPeerId = hostId;
            this.connectAsGuest(hostId);
        } else {
            console.log('📌 [Guest] No host parameter found. Running in standalone mode.');
        }
    }

    /**
     * ゲストデバイスとしてホストに接続
     */
    async connectAsGuest(hostId) {
        try {
            // hostIdを正確なUUID形式に抽出（念のため）
            const uuidRegex = /^([0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12})/i;
            const match = String(hostId).match(uuidRegex);
            const cleanHostId = match ? match[1] : hostId;
            
            console.log('📱 [Guest] Original hostId:', hostId);
            console.log('📱 [Guest] Cleaned hostId:', cleanHostId);
            
            console.log('📱 [Guest] Initializing WebRTCManager...');
            
            // WebRTCManagerを初期化
            if (!this.webrtcManager) {
                this.webrtcManager = new WebRTCManager(
                    (data) => {
                        console.log('📥 [Guest] File received callback triggered');
                        this.handleFileReceived(data);
                    },
                    (data) => {
                        console.log('📄 [Guest] Page change callback triggered');
                        this.handlePageChangeFromPeer(data);
                    },
                    (peerId) => {
                        console.log('✅ [Guest] Device connected callback triggered:', peerId);
                        this.handleDeviceConnected(peerId);
                    },
                    (peerId) => {
                        console.log('🔌 [Guest] Device disconnected callback triggered:', peerId);
                        this.handleDeviceDisconnected(peerId);
                    },
                    (data) => {
                        console.log('📡 [Guest] View sync callback triggered');
                        this.handleViewSyncFromPeer(data);
                    },
                    (order) => {
                        console.log('📊 [Guest] Connection order callback triggered:', order);
                        this.setGuestConnectionOrder(order);
                    },
                    (progress) => this.handleFileProgress(progress)
                );
            }

            console.log('📱 [Guest] Connecting to host:', cleanHostId);
            
            // タイムアウト設定（30秒）
            const connectionPromise = this.webrtcManager.connectToHost(cleanHostId);
            const timeoutPromise = new Promise((_, reject) => 
                setTimeout(() => reject(new Error('Connection timeout after 30 seconds')), 30000)
            );
            
            await Promise.race([connectionPromise, timeoutPromise]);
            console.log('✅ [Guest] Connected to host successfully!');
            
            // ゲスト接続後、ページオフセット設定を確認または表示
            this.handleGuestConnectionEstablished();
            
        } catch (err) {
            console.error('❌ [Guest] Failed to connect to host:', err);
            console.error('Error details:', err.message);
            
            // タイムアウトエラーの場合、URLから?host=???を削除してスタンドアロンモードに戻す
            if (err.message.includes('Connection timeout')) {
                console.log('⏱️ [Guest] Connection timeout detected. Removing host parameter from URL.');
                this.removeHostParameterFromUrl();
            } else {
                // その他のエラーの場合もURL削除
                console.log('❌ [Guest] Connection failed. Removing host parameter from URL.');
                this.removeHostParameterFromUrl();
            }
        }
    }

    /**
     * ゲスト接続確立後の処理
     */
    handleGuestConnectionEstablished() {
        console.log('🎯 Guest connection established - checking page offset settings');
        
        // ゲストデバイスのみオフセット設定を処理
        if (!this.isHost) {
            // Cookieからページオフセット設定を取得
            const savedOffsetType = this.getPageOffsetCookie();
            
            if (savedOffsetType !== null) {
                // Cookie設定がある場合、それを使用
                console.log('✅ Using saved page offset type:', savedOffsetType);
                this.pageOffsetType = savedOffsetType;
            } else {
                // Cookie未設定の場合、ダイアログを表示
                console.log('❓ No saved page offset type - showing dialog');
                this.showPageOffsetDialog();
            }
        }
    }

    /**
     * URLから?host=???パラメータを削除
     */
    removeHostParameterFromUrl() {
        const url = new URL(window.location);
        url.searchParams.delete('host');
        window.history.replaceState({}, document.title, url.toString());
        console.log('✅ [Guest] URL updated. New URL:', url.toString());
    }

    /**
     * QRコードダイアログを表示
     */
    showQRDialog() {
        this.elements.webrtcDialog.classList.remove('hidden');

        // QRコードをリセット
        this.elements.qrCode.innerHTML = '';
        
        if (!this.webrtcManager) {
            this.initializeWebRTC();
        } else {
            // 既に初期化済みの場合もQRコードを再表示
            this.displayQRCode();
        }
    }

    /**
     * QRコードを表示
     */
    displayQRCode() {
        if (!this.hostPeerId) {
            console.error('Cannot display QR code: hostPeerId not set');
            return;
        }
        
        const connectionUrl = `${window.location.origin}${window.location.pathname}?host=${this.hostPeerId}`;
        
        console.log('📱 [Host] Displaying QR Code URL:', connectionUrl);
        
        this.elements.qrCode.innerHTML = '';
        new QRCode(this.elements.qrCode, {
            text: connectionUrl,
            width: 200,
            height: 200,
            colorDark: getComputedStyle(document.documentElement).getPropertyValue('--primary').trim(),
            colorLight: getComputedStyle(document.documentElement).getPropertyValue('--bg-dark').trim()
        });
        
        this.elements.connectionCode.textContent = `ホストID: ${this.hostPeerId}`;
    }

    /**
     * QRコードスキャナーを表示
     */
    showQRScanner() {
        const qrScannerDialog = document.getElementById('qrScannerDialog');
        if (!qrScannerDialog) {
            console.error('QR Scanner dialog not found');
            return;
        }

        qrScannerDialog.classList.remove('hidden');

        // Html5Qrcodeライブラリが読み込まれているか確認
        if (typeof Html5Qrcode === 'undefined') {
            console.error('Html5Qrcode library not loaded');
            alert('QRコードスキャナーライブラリが読み込まれていません');
            this.closeQRScanner();
            return;
        }

        // 既にスキャナーが起動している場合は何もしない
        if (this.html5QrcodeScanner) {
            console.log('QRスキャナーは既に起動しています');
            return;
        }

        // QRコードスキャナーを初期化
        this.html5QrcodeScanner = new Html5Qrcode("qrReader");

        // カメラでスキャン開始
        const config = {
            fps: 10,
            qrbox: { width: 250, height: 250 },
            aspectRatio: 1.0,
            disableFlip: false
        };

        this.html5QrcodeScanner.start(
            { facingMode: "environment" }, // 背面カメラを優先
            config,
            (decodedText, decodedResult) => {
                console.log('✅ QRコード読み取り成功:', decodedText);
                // 一度読み取ったら即座に処理
                this.handleQRCodeScanned(decodedText);
            },
            (errorMessage) => {
                // スキャンエラーは頻繁に発生するので、ログに出力しない
            }
        ).catch(err => {
            console.error('❌ カメラ起動エラー:', err);
            let errorMsg = 'カメラの起動に失敗しました。';
            
            if (err.name === 'NotAllowedError' || err.name === 'PermissionDeniedError') {
                errorMsg = 'カメラへのアクセスが拒否されました。ブラウザの設定でカメラの使用を許可してください。';
            } else if (err.name === 'NotFoundError' || err.name === 'DevicesNotFoundError') {
                errorMsg = 'カメラが見つかりません。デバイスにカメラが接続されているか確認してください。';
            } else if (err.name === 'NotReadableError' || err.name === 'TrackStartError') {
                errorMsg = 'カメラが他のアプリケーションで使用中の可能性があります。';
            }
            
            alert(errorMsg);
            this.closeQRScanner();
        });
    }

    /**
     * QRコードスキャナーを閉じる
     */
    closeQRScanner() {
        const qrScannerDialog = document.getElementById('qrScannerDialog');
        if (qrScannerDialog) {
            qrScannerDialog.classList.add('hidden');
        }

        // スキャナーを停止
        if (this.html5QrcodeScanner) {
            this.html5QrcodeScanner.stop()
                .then(() => {
                    console.log('QRスキャナーを停止しました');
                    this.html5QrcodeScanner = null;
                })
                .catch(err => {
                    console.error('QRスキャナー停止エラー:', err);
                    this.html5QrcodeScanner = null;
                });
        }
    }

    /**
     * QRコードがスキャンされた時の処理
     * @param {string} decodedText - スキャンされたQRコードのテキスト
     */
    handleQRCodeScanned(decodedText) {
        console.log('🔍 Scanned QR Code:', decodedText);

        try {
            // URLからホストIDを抽出して検証
            const url = new URL(decodedText);
            const hostId = url.searchParams.get('host');

            if (hostId) {
                console.log('✅ ホストIDを検出:', hostId);
                console.log('🔄 URLにリダイレクトします:', decodedText);
                
                // 成功のフィードバック
                const infoText = document.querySelector('#qrScannerDialog .info-text');
                if (infoText) {
                    infoText.textContent = '✅ QRコード読み取り成功！接続中...';
                    infoText.style.color = 'var(--success)';
                }
                
                // スキャナーを停止してからリダイレクト
                if (this.html5QrcodeScanner) {
                    this.html5QrcodeScanner.stop()
                        .then(() => {
                            console.log('QRスキャナーを停止しました');
                            this.html5QrcodeScanner = null;
                            // QRコードのURLに直接リダイレクト
                            // これによりURLパラメータが設定され、checkGuestConnection()が自動的に接続を開始します
                            setTimeout(() => {
                                window.location.href = decodedText;
                            }, 500); // 成功メッセージを表示するために少し待つ
                        })
                        .catch(err => {
                            console.error('QRスキャナー停止エラー:', err);
                            // エラーが発生してもリダイレクトは実行
                            this.html5QrcodeScanner = null;
                            window.location.href = decodedText;
                        });
                } else {
                    // スキャナーが既に停止している場合は即座にリダイレクト
                    window.location.href = decodedText;
                }
            } else {
                console.error('❌ QRコードにホストIDが含まれていません');
                this.closeQRScanner();
                alert('無効なQRコードです。正しいQRコードをスキャンしてください。');
            }
        } catch (error) {
            console.error('❌ QRコード解析エラー:', error);
            this.closeQRScanner();
            alert('QRコードの解析に失敗しました。URLが正しくありません。');
        }
    }

    /**
     * WebRTC初期化
     * @param {boolean} showQRCode - QRコードを表示するかどうか（デフォルト: true）
     */
    async initializeWebRTC(showQRCode = true) {
        // 既に初期化済みの場合は、QRコードを再表示するのみ
        if (this.webrtcManager && this.isHost && this.hostPeerId) {
            console.log('✅ WebRTCManager already initialized. hostPeerId:', this.hostPeerId);
            if (showQRCode) {
                this.displayQRCode();
            }
            return;
        }

        console.log('🚀 Initializing WebRTC...');
        
        // WebRTCManagerのコールバック定義
        this.webrtcManager = new WebRTCManager(
            (data) => this.handleFileReceived(data),
            (data) => this.handlePageChangeFromPeer(data),
            (peerId) => this.handleDeviceConnected(peerId),
            (peerId) => this.handleDeviceDisconnected(peerId),
            (data) => this.handleViewSyncFromPeer(data), // ビュー同期コールバック
            (order) => this.setGuestConnectionOrder(order), // 接続順序コールバック
            (progress) => this.handleFileProgress(progress) // ファイル転送進捗コールバック
        );

        try {
            const myPeerId = await this.webrtcManager.startAsHost();
            this.isHost = true;
            this.hostPeerId = myPeerId;
            
            // ホストの場合、常に「同じページを表示」に設定
            this.pageOffsetType = 'same';
            console.log('🏠 [Host] pageOffsetType set to: same');
            
            console.log('🏠 [Host] myPeerId:', myPeerId);
            console.log('🏠 [Host] window.location.origin:', window.location.origin);
            console.log('🏠 [Host] window.location.pathname:', window.location.pathname);
            
            // QRコードを表示（必要な場合）
            if (showQRCode) {
                this.displayQRCode();
            }
            
        } catch (err) {
            console.error('❌ WebRTC initialization error:', err);
            alert('WebRTC接続の初期化に失敗しました');
            throw err; // エラーを再スローして、呼び出し元で処理できるようにする
        }
    }

    /**
     * ファイル転送進捗の処理
     */
    handleFileProgress(progress) {
        if (progress.error) {
            this.hideProgress();
            alert(progress.error);
            return;
        }
        console.log('📊 [App] File progress:', progress.fileName, `${progress.received}/${progress.total} bytes`);
        const percentage = (progress.received / progress.total) * 100;
        this.showProgress();
        this.updateProgress(percentage);
        
        // ダウンロード完了時にプログレスバーを非表示
        if (percentage >= 100) {
            setTimeout(() => this.hideProgress(), 500);
        }
    }

    /**
     * ファイル受信時の処理
     */
    handleFileReceived(data) {
        console.log('📥 [App] handleFileReceived called with:', data.fileName, 'Type:', data.fileType);
        console.log('📥 [App] File data size:', data.data?.length, 'Data type:', typeof data.data);
        
        // 受信したファイルデータを保存
        this.currentFileData = new Uint8Array(data.data);
        this.currentFileName = data.fileName;
        this.currentFileType = data.fileType;
        
        console.log('📥 [App] Saved file data. Creating blob...');
        
        // ファイルデータをBlob化してロード
        const blob = new Blob([data.data], { type: data.fileType });
        
        console.log('📥 [App] Blob created. Size:', blob.size, 'Type:', blob.type);
        
        const reader = new FileReader();
        reader.onload = async (e) => {
            console.log('📥 [App] FileReader onload triggered');
            const fileData = new Uint8Array(e.target.result);
            
            if (data.fileType === 'application/pdf') {
                try {
                    console.log('📥 [App] Loading PDF...');
                    this.pdfDoc = await pdfjsLib.getDocument({ data: fileData }).promise;
                    this.totalPages = this.pdfDoc.numPages;
                    this.currentFileIndex = 0;
                    this.currentPageIndex = 0;
                    console.log('✅ [App] PDF loaded. totalPages:', this.totalPages);
                    
                    // ビューアを表示
                    this.elements.startScreen.classList.add('hidden');
                    this.elements.viewerContainer.classList.remove('hidden');
                    this.elements.fileName.textContent = data.fileName;
                    this.updatePageIndicator();
                    this.updatePageSlider();
                    this.updateLayoutMode();
                    this.resizeCanvas();

                    this.saveRecentFile(data.fileName, data.fileType, this.currentFileData, this.totalPages);
                    
                } catch (err) {
                    console.error('❌ [App] PDF read error:', err);
                    alert('PDFが読み込めません: ' + err.message);
                }
            } else if (['image/jpeg', 'image/png', 'image/gif'].includes(data.fileType)) {
                this.pdfDoc = null;
                this.totalPages = 1;
                this.currentFileIndex = 0;
                this.currentPageIndex = 0;
                this.currentFileDisplay = e.target.result;
                
                console.log('✅ [App] Image loaded');
                
                // ビューアを表示
                this.elements.startScreen.classList.add('hidden');
                this.elements.viewerContainer.classList.remove('hidden');
                this.elements.fileName.textContent = data.fileName;
                this.updatePageIndicator();
                this.updatePageSlider();
                this.updateLayoutMode();
                this.resizeCanvas();

                this.saveRecentFile(data.fileName, data.fileType, this.currentFileData, this.totalPages);
            } else {
                console.error('❌ [App] Unsupported file type:', data.fileType);
                alert('対応していないファイル形式です: ' + data.fileType);
            }
        };
        
        reader.onerror = (err) => {
            console.error('❌ [App] FileReader error:', err);
        };
        
        console.log('📥 [App] Starting FileReader.readAsArrayBuffer()');
        reader.readAsArrayBuffer(blob);
    }

    /**
     * 共有機能を実行
     */
    async handleShare() {
        console.log('📤 handleShare called');
        console.log('📤 hostPeerId:', this.hostPeerId);
        console.log('📤 navigator.share available:', !!navigator.share);
        console.log('📤 isSecureContext:', window.isSecureContext);
        
        // hostPeerIdが設定されていない場合は、WebRTCを初期化する必要がある
        if (!this.hostPeerId) {
            console.log('📤 hostPeerId not set - initializing WebRTC...');
            
            // Web Share APIが利用可能でも、WebRTC初期化の非同期処理で
            // ユーザージェスチャーコンテキストが失われる可能性が高いため、
            // 先にWebRTCを初期化してからフォールバックを使用
            try {
                await this.initializeWebRTC(false); // QRコードを表示せずに初期化
                console.log('📤 WebRTC initialized. hostPeerId:', this.hostPeerId);
                
                // 初期化完了後、フォールバック（クリップボード）を使用
                // ※ここではWeb Share APIは使わない（ユーザージェスチャーコンテキストが失われているため）
                const connectionUrl = `${window.location.origin}${window.location.pathname}?host=${this.hostPeerId}`;
                console.log('📤 Using fallback after WebRTC initialization');
                this.fallbackShare(connectionUrl);
            } catch (err) {
                console.error('📤 Failed to initialize WebRTC:', err);
                alert('接続の初期化に失敗しました');
            }
            return;
        }
        
        const connectionUrl = `${window.location.origin}${window.location.pathname}?host=${this.hostPeerId}`;
        console.log('📤 Connection URL:', connectionUrl);
        
        if (!navigator.share) {
            console.log('📤 Web Share API not available - using fallback');
            this.fallbackShare(connectionUrl);
            return;
        }

        try {
            console.log('📤 Calling navigator.share...');
            const shareData = {
                title: 'SuperSheets Music - デバイス接続',
                url: connectionUrl
            };
            console.log('📤 Share data:', shareData);
            
            // Web Share APIがサポートするかチェック
            if (navigator.canShare && !navigator.canShare(shareData)) {
                console.warn('📤 canShare returned false - using fallback');
                this.fallbackShare(connectionUrl);
                return;
            }
            
            await navigator.share(shareData);
            console.log('📤 Share successful');
        } catch (err) {
            console.error('📤 Share error:', err.name, err.message);
            console.error('📤 Full error:', err);
            if (err.name !== 'AbortError') {
                console.log('📤 Share failed - using fallback');
                this.fallbackShare(connectionUrl);
            } else {
                console.log('📤 Share cancelled by user');
            }
        }
    }

    /**
     * 共有のフォールバック処理
     */
    fallbackShare(connectionUrl) {
        // クリップボードへのコピーを試みる
        if (navigator.clipboard && navigator.clipboard.writeText) {
            navigator.clipboard.writeText(connectionUrl).then(() => {
                alert('接続URLをコピーしました');
            }).catch(err => {
                console.error('Clipboard copy failed:', err);
                alert('接続URL:\n' + connectionUrl + '\n\nこのURLを別のデバイスで開いてください');
            });
        } else {
            alert('接続URL:\n' + connectionUrl + '\n\nこのURLを別のデバイスで開いてください');
        }
    }

    /**
     * ページ変更を受信
     * ホストからのページ同期、またはゲストからのページ変更を処理
     */
    handlePageChangeFromPeer(data) {
        console.log('📄 Page change from peer:', data.pageIndex, 'type:', data.type, 'fromPeerId:', data.fromPeerId);
        
        // ゲストからのメッセージの場合、ホストが他のゲストに同期を広げる
        if (this.isHost && data.type === 'page-change-from-guest') {
            console.log('🏠 [Host] Guest sent page change - applying and broadcasting to other guests');
            this.currentPageIndex = data.pageIndex;
            this.updatePageIndicator();
            this.updatePageSlider();
            this.render();
            
            // 送信元ゲストを除外して他のゲストにブロードキャスト
            if (this.webrtcManager) {
                if (this.isLandscapeMode) {
                    const scrollY = this.elements.sheetContainer.scrollTop;
                    // 横画面はviewSync で送信（こちらも送信元を除外）
                    this.broadcastViewSyncExcept(this.currentPageIndex, scrollY, this.totalPages, data.fromPeerId);
                } else {
                    // 送信元ゲスト以外にブロードキャスト
                    this.webrtcManager.broadcastPageChange(this.currentPageIndex, this.totalPages, data.fromPeerId);
                }
            }
        } else {
            // ホストからのメッセージの場合（ゲストが受信）、またはホストが自分で送った場合
            console.log('📄 [Guest/Other] Received page change from host/other');
            this.currentPageIndex = data.pageIndex;
            
            console.log('📄 Updated currentPageIndex to:', this.currentPageIndex, 'which will display as:', this.getDisplayedPageIndex());
            this.updateDisplayedPage();
        }
    }

    /**
     * スクロール時にビュー状態を同期
     */
    handleScroll() {
        if (!this.webrtcManager || !this.isLandscapeMode) {
            return;
        }

        const currentScrollY = this.elements.sheetContainer.scrollTop;
        
        // スクロール位置が大きく変わった時だけ同期（パフォーマンス向上）
        const scrollDiff = Math.abs(currentScrollY - this.lastSyncScrollY);
        if (scrollDiff > 50) { // 50px 以上の差がある場合のみ同期
            console.log('📜 Scroll detected - Y:', currentScrollY, 'Diff:', scrollDiff);
            
            if (this.isHost) {
                // ホストの場合：全ゲストに送信
                this.broadcastViewSync(this.currentPageIndex, currentScrollY, this.totalPages);
            } else {
                // ゲストの場合：ホストに送信
                this.webrtcManager.sendViewSyncToHost(this.currentPageIndex, currentScrollY, this.totalPages, this.isLandscapeMode);
            }
        }
    }

    /**
     * ピアからのビュー同期情報を処理
     */
    handleViewSyncFromPeer(data) {
        console.log('📡 View sync from peer - Page:', data.pageIndex, 'ScrollY:', data.scrollY, 'Type:', data.type, 'fromPeerId:', data.fromPeerId);
        
        // ゲストからのメッセージの場合、ホストが他のゲストに同期
        if (this.isHost && data.type === 'view-sync-from-guest') {
            console.log('🏠 [Host] Guest sent view sync - applying and broadcasting to other guests');
            this.currentPageIndex = data.pageIndex;
            this.updateDisplayedPage();
            
            // 横画面モードでスクロール位置も同期
            if (data.isLandscapeMode && this.isLandscapeMode) {
                console.log('📜 Applying scroll position:', data.scrollY);
                setTimeout(() => {
                    this.elements.sheetContainer.scrollTop = data.scrollY;
                    this.lastSyncScrollY = data.scrollY;
                }, 0);
            }
            
            // 送信元ゲストを除外して他のゲストにブロードキャスト
            this.broadcastViewSyncExcept(this.currentPageIndex, data.scrollY, this.totalPages, data.fromPeerId);
        } else {
            // ホストからのメッセージ（ゲストが受信）
            console.log('📡 [Guest/Other] Received view sync from host/other');
            this.currentPageIndex = data.pageIndex;
            this.updateDisplayedPage();
            
            // 横画面モードでスクロール位置も同期
            if (data.isLandscapeMode && this.isLandscapeMode) {
                console.log('📜 Applying scroll position:', data.scrollY);
                setTimeout(() => {
                    this.elements.sheetContainer.scrollTop = data.scrollY;
                    this.lastSyncScrollY = data.scrollY;
                }, 0);
            }
        }
    }

    /**
     * デバイス接続時の処理
     */
    handleDeviceConnected(peerId) {
        console.log('✅ Device connected:', peerId);
        this.connectedDevices.push(peerId);
        
        // ホストの場合、接続したゲストに現在のファイルを送信
        if (this.isHost && this.currentFileData) {
            console.log('Host: Sending current file to guest...');
            this.sendFileToDevice(peerId);
        }
    }

    /**
     * デバイス切断時の処理
     */
    handleDeviceDisconnected(peerId) {
        console.log('🔌 Device disconnected:', peerId);
        this.connectedDevices = this.connectedDevices.filter(id => id !== peerId);
        this.connectedGuestOffsets.delete(peerId);
    }

    /**
     * ファイルをデバイスに送信
     */
    async sendFileToDevice(peerId) {
        if (!this.webrtcManager) {
            console.error('⚠️ Cannot send file: no webrtcManager');
            return;
        }
        
        if (!this.currentFileData) {
            console.error('⚠️ Cannot send file: no currentFileData');
            console.log('Debug info:');
            console.log('  - currentFileName:', this.currentFileName);
            console.log('  - currentFileType:', this.currentFileType);
            console.log('  - currentFileData:', this.currentFileData);
            return;
        }

        console.log('📤 Sending file to device:', peerId);
        console.log('File info - Name:', this.currentFileName, 'Type:', this.currentFileType, 'Size:', this.currentFileData.length, 'Constructor:', this.currentFileData.constructor.name);
        
        await this.webrtcManager.sendFile(
            this.currentFileData,
            this.currentFileName,
            this.currentFileType
        );
    }

    /**
     * 全接続デバイスにファイルをブロードキャスト
     */
    async broadcastFileToAllDevices() {
        if (!this.webrtcManager || !this.currentFileData) {
            console.error('⚠️ Cannot broadcast file: webrtcManager or currentFileData missing');
            return;
        }

        console.log('📡 [Host] Broadcasting file to all connected guests');
        console.log('File info - Name:', this.currentFileName, 'Type:', this.currentFileType, 'Size:', this.currentFileData.length);

        // WebRTCManagerの全接続にファイルを送信
        for (const [peerId, conn] of this.webrtcManager.connections) {
            try {
                console.log('📤 Sending file to peer:', peerId);
                const message = {
                    type: 'file',
                    fileName: this.currentFileName,
                    fileType: this.currentFileType,
                    data: this.currentFileData
                };
                conn.send(message);
            } catch (err) {
                console.error('❌ Error sending file to', peerId, ':', err);
            }
        }
    }

    /**
     * キーボード操作
     */
    handleKeyboard(event) {
        console.log('キーボードイベント:', event.key, 'currentFileIndex:', this.currentFileIndex, 'isLandscapeMode:', this.isLandscapeMode);
        
        // ファイルが読み込まれていない場合は何もしない
        if (this.currentFileIndex === -1) {
            console.log('ファイルが読み込まれていません');
            return;
        }

        // 入力フィールドにフォーカスがある場合は処理しない
        if (event.target.tagName === 'INPUT' || event.target.tagName === 'TEXTAREA') {
            return;
        }

        console.log('キーボード操作を実行:', event.key);

        // ランドスケープモード時はスクロール動作
        if (this.isLandscapeMode) {
            const scrollAmount = this.elements.sheetContainer.clientHeight * 0.3; // 画面の30%分スクロール
            
            switch(event.key) {
                case 'ArrowUp':
                case 'PageUp':
                    event.preventDefault();
                    event.stopPropagation();
                    console.log('上にスクロール');
                    this.elements.sheetContainer.scrollBy({ top: -scrollAmount, behavior: 'smooth' });
                    break;
                case 'ArrowDown':
                case 'PageDown':
                case ' ': // スペースキー
                    event.preventDefault();
                    event.stopPropagation();
                    console.log('下にスクロール');
                    this.elements.sheetContainer.scrollBy({ top: scrollAmount, behavior: 'smooth' });
                    break;
                case 'ArrowLeft':
                case 'ArrowRight':
                    // ランドスケープモード時は左右キーは何もしない
                    event.preventDefault();
                    event.stopPropagation();
                    console.log('ランドスケープモード時は左右キーは無効');
                    break;
                case 'Home':
                    event.preventDefault();
                    event.stopPropagation();
                    console.log('最初にスクロール');
                    this.elements.sheetContainer.scrollTo({ top: 0, behavior: 'smooth' });
                    break;
                case 'End':
                    event.preventDefault();
                    event.stopPropagation();
                    console.log('最後にスクロール');
                    this.elements.sheetContainer.scrollTo({ top: this.elements.sheetContainer.scrollHeight, behavior: 'smooth' });
                    break;
            }
            return;
        }

        // ポートレートモード時（通常のページめくり）
        switch(event.key) {
            case 'ArrowLeft':
            case 'ArrowUp':
            case 'PageUp':
                event.preventDefault();
                event.stopPropagation();
                console.log('前のページへ');
                this.previousPage();
                break;
            case 'ArrowRight':
            case 'ArrowDown':
            case 'PageDown':
            case ' ': // スペースキー
                event.preventDefault();
                event.stopPropagation();
                console.log('次のページへ');
                this.nextPage();
                break;
            case 'Home':
                event.preventDefault();
                event.stopPropagation();
                console.log('最初のページへ');
                this.goToPage(0);
                break;
            case 'End':
                event.preventDefault();
                event.stopPropagation();
                console.log('最後のページへ');
                this.goToPage(this.totalPages - 1);
                break;
            case '+':
            case '=':
                event.preventDefault();
                event.stopPropagation();
                console.log('ズームイン');
                this.zoomIn();
                break;
            case '-':
                event.preventDefault();
                event.stopPropagation();
                console.log('ズームアウト');
                this.zoomOut();
                break;
        }
    }

    /**
     * トラックパッド/ピンチ（Safari gesture events）
     */
    handleGestureStart(e) {
        if (this.currentFileIndex === -1) return;
        e.preventDefault();
        e.stopPropagation();
        this.touchState.gestureStartZoom = this.zoom;
    }

    handleGestureChange(e) {
        if (this.currentFileIndex === -1) return;
        e.preventDefault();
        e.stopPropagation();
        const scale = e.scale || 1;
        this.zoom = Math.max(0.5, Math.min(this.touchState.gestureStartZoom * scale, 3));
        this.render();
    }

    handleGestureEnd(e) {
        if (this.currentFileIndex === -1) return;
        e.preventDefault();
        e.stopPropagation();
    }

    /**
     * ポインター開始（タッチ、マウス、ペン対応）
     * 複数ポインター追跡を初期化
     */
    handlePointerDown(e) {
        console.log('🖱️ handlePointerDown - pointerType:', e.pointerType, 'isPrimary:', e.isPrimary, 'pointerId:', e.pointerId);
        if (this.currentFileIndex === -1) return;
        
        // プライマリポインター（タッチの場合は最初のタッチ）のみ処理
        if (!e.isPrimary) {
            // セカンダリポインター（2番目以上のタッチ）の開始を記録
            console.log('📍 セカンダリポインター開始：', e.pointerId);
            return;
        }
        
        this.touchState.startX = e.clientX;
        this.touchState.startY = e.clientY;
        this.touchState.startTime = Date.now();
        console.log('📍 プライマリポインター位置:', this.touchState.startX, this.touchState.startY);
    }

    /**
     * ポインター移動（単一ポインター用）
     */
    handlePointerMove(e) {
        if (this.currentFileIndex === -1) return;
        // プライマリポインターのみ処理
        if (!e.isPrimary) return;
    }

    /**
     * ポインター終了（タップ、スワイプ判定）
     * 重複処理を防ぐため、Pointer Events のみで処理
     */
    handlePointerUp(e) {
        console.log('🖱️ handlePointerUp - pointerType:', e.pointerType, 'isPrimary:', e.isPrimary, 'isLandscapeMode:', this.isLandscapeMode);
        if (this.currentFileIndex === -1) return;
        if (!e.isPrimary) return;

        const endX = e.clientX;
        const endY = e.clientY;
        const deltaX = endX - this.touchState.startX;
        const deltaY = endY - this.touchState.startY;
        const absDeltaX = Math.abs(deltaX);
        const absDeltaY = Math.abs(deltaY);
        const duration = Date.now() - this.touchState.startTime;
        console.log('📊 ポインター分析 - 移動:', absDeltaX, absDeltaY, '時間:', duration, 'ms');

        // タップ判定（移動が少なく、時間が短い）
        const tapThreshold = 10;
        const tapTimeThreshold = 300; // 300ms以内
        
        if (absDeltaX < tapThreshold && absDeltaY < tapThreshold && duration < tapTimeThreshold) {
            console.log('✓ タップと判定');
            
            // 上部タップでメニュー表示/非表示切り替え
            const topThreshold = 80;
            if (this.touchState.startY < topThreshold) {
                console.log('🎯 上部タップ - メニュー表示切り替え');
                e.preventDefault();
                this.toggleMenu();
                return;
            }
            
            // ランドスケープモード時：上部タップのみ有効（メニュー表示）
            // 端タップはスクロール可能なため無効化
            if (this.isLandscapeMode) {
                console.log('ランドスケープモード - 端タップは無効');
                return;
            }
            
            // ポートレートモード時：画面端タップでページ移動
            const edgeThreshold = 100;
            if (this.touchState.startX < edgeThreshold) {
                console.log('🎯 左端タップ - 前ページへ');
                e.preventDefault();
                this.previousPage();
                return;
            } else if (this.touchState.startX > this.elements.sheetContainer.clientWidth - edgeThreshold) {
                console.log('🎯 右端タップ - 次ページへ');
                e.preventDefault();
                this.nextPage();
                return;
            }
            return;
        }

        // スワイプ判定（50px以上の移動）
        const swipeThreshold = 50;
        
        if (this.isLandscapeMode) {
            // ランドスケープモード時：縦スワイプでスクロール
            if (absDeltaY > swipeThreshold && absDeltaY > absDeltaX) {
                console.log('✓ 縦スワイプと判定');
                e.preventDefault();
                const scrollAmount = this.elements.sheetContainer.clientHeight * 0.5;
                if (deltaY > 0) {
                    console.log('縦スワイプ上 - 上にスクロール');
                    this.elements.sheetContainer.scrollBy({ top: -scrollAmount, behavior: 'smooth' });
                } else {
                    console.log('縦スワイプ下 - 下にスクロール');
                    this.elements.sheetContainer.scrollBy({ top: scrollAmount, behavior: 'smooth' });
                }
                return;
            }
        } else {
            // ポートレートモード時：横スワイプでページ移動
            if (absDeltaX > swipeThreshold && absDeltaX > absDeltaY) {
                console.log('✓ 横スワイプと判定');
                e.preventDefault();
                if (deltaX > 0) {
                    console.log('スワイプ左 - 前ページへ');
                    this.previousPage();
                } else {
                    console.log('スワイプ右 - 次ページへ');
                    this.nextPage();
                }
                return;
            }
        }
    }

    /**
     * ポインターキャンセル
     */
    handlePointerCancel(e) {
        console.log('🖱️ handlePointerCancel');
        this.touchState.isMultiTouch = false;
    }

    /**
     * メニュー表示/非表示切り替え
     */
    toggleMenu() {
        console.log('toggleMenu - menuVisible:', this.menuVisible, '→', !this.menuVisible);
        
        // 既存のタイマーがあればキャンセル
        if (this.menuHideTimer) {
            clearTimeout(this.menuHideTimer);
            this.menuHideTimer = null;
        }
        
        this.menuVisible = !this.menuVisible;
        this.updateMenuVisibility();
        
        // メニューが表示された場合、5秒後に自動的に非表示にする
        if (this.menuVisible) {
            this.menuHideTimer = setTimeout(() => {
                console.log('メニュー自動非表示タイマー発火');
                this.menuVisible = false;
                this.updateMenuVisibility();
                this.menuHideTimer = null;
            }, 5000); // 5秒後
        }
    }

    /**
     * メニュー表示状態を更新
     */
    updateMenuVisibility() {
        console.log('updateMenuVisibility - menuVisible:', this.menuVisible);
        if (this.menuVisible) {
            console.log('メニュー表示');
            this.elements.topMenu?.classList.remove('hidden');
            this.elements.bottomMenu?.classList.remove('hidden');
        } else {
            console.log('メニュー非表示');
            this.elements.topMenu?.classList.add('hidden');
            this.elements.bottomMenu?.classList.add('hidden');
        }
    }

    updateLayoutMode() {
        this.isLandscapeMode = window.innerWidth > window.innerHeight;
        document.body.classList.toggle('landscape', this.isLandscapeMode);
    }

    async renderLandscape() {
        if (!this.pdfDoc && !this.currentFileDisplay) return;
        const containerWidth = this.elements.sheetContainer.clientWidth;
        const dpr = window.devicePixelRatio || 1;
        const key = `${containerWidth}-${this.zoom}-${this.totalPages}-${this.currentFileDisplay ? 'img' : 'pdf'}`;

        if (this.landscapeRenderKey === key && this.pageCanvases.length) {
            this.scrollToCurrentPage();
            this.hideLoading();
            return;
        }

        this.landscapeRenderKey = key;
        const token = ++this.landscapeRenderToken;
        this.elements.pageStack.innerHTML = '';
        this.pageCanvases = [];

        if (this.pdfDoc) {
            for (let i = 1; i <= this.totalPages; i++) {
                if (token !== this.landscapeRenderToken) return;
                const page = await this.pdfDoc.getPage(i);
                const baseViewport = page.getViewport({ scale: 1 });
                const scale = (containerWidth * dpr / baseViewport.width) * this.zoom;
                const viewport = page.getViewport({ scale });

                const canvas = document.createElement('canvas');
                canvas.className = 'page-canvas';
                canvas.width = viewport.width;
                canvas.height = viewport.height;
                canvas.style.width = `${viewport.width / dpr}px`;
                canvas.style.height = `${viewport.height / dpr}px`;

                const ctx = canvas.getContext('2d');
                await page.render({ canvasContext: ctx, viewport }).promise;
                this.elements.pageStack.appendChild(canvas);
                this.pageCanvases.push(canvas);
            }
        } else if (this.currentFileDisplay) {
            const canvas = document.createElement('canvas');
            canvas.className = 'page-canvas';
            const img = new Image();
            img.onload = () => {
                const scale = (containerWidth * dpr / img.width) * this.zoom;
                canvas.width = img.width * scale;
                canvas.height = img.height * scale;
                canvas.style.width = `${canvas.width / dpr}px`;
                canvas.style.height = `${canvas.height / dpr}px`;
                const ctx = canvas.getContext('2d');
                ctx.drawImage(img, 0, 0, canvas.width, canvas.height);
                this.hideLoading();
            };
            img.onerror = () => {
                console.error('Image loading failed in landscape mode');
                this.hideLoading();
            };
            img.src = this.currentFileDisplay;
            this.elements.pageStack.appendChild(canvas);
            this.pageCanvases.push(canvas);
        }

        this.scrollToCurrentPage();
        this.hideLoading();
    }

    scrollToCurrentPage() {
        if (!this.isLandscapeMode) return;
        const canvas = this.pageCanvases[this.currentPageIndex];
        if (canvas) {
            canvas.scrollIntoView({ behavior: 'smooth', block: 'start' });
        }
    }

    /**
     * マウスホイール操作
     */
    handleWheel(e) {
        if (this.currentFileIndex === -1) return;

        if (e.ctrlKey || e.metaKey) {
            e.preventDefault();
            if (e.deltaY < 0) {
                this.zoomIn();
            } else {
                this.zoomOut();
            }
        }
    }
}

// アプリケーション起動
console.log('=== app.js スクリプト読み込み完了 ===');
console.log('document.readyState:', document.readyState);

function initApp() {
    console.log('=== initApp 実行開始 ===');
    console.log('SuperSheetsApp を初期化します');
    const app = new SuperSheetsApp();
    console.log('SuperSheetsApp 初期化完了:', app);
    
    // グローバルにアクセスできるようにする（デバッグ用）
    window.superSheetsApp = app;
    console.log('window.superSheetsApp にアプリケーションインスタンスを設定しました');
}

// DOMの準備状態に応じて初期化
if (document.readyState === 'loading') {
    console.log('DOMはまだ読み込み中です。DOMContentLoadedを待ちます');
    document.addEventListener('DOMContentLoaded', initApp);
} else {
    console.log('DOMは既に読み込み済みです。すぐに初期化します');
    initApp();
}

// スクリプトが読み込まれた直後にもテスト
console.log('今すぐキーボードをテスト - キーを押してください');
window.addEventListener('keydown', (e) => {
    console.log('🔥🔥🔥 即時キーボードテスト 🔥🔥🔥', e.key, e.code);
}, false);
