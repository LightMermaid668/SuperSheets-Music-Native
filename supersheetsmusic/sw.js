/**
 * Service Worker for SuperSheets Music
 * PWA対応・オフライン機能・キャッシング
 */

// キャッシュバージョン（ファイル更新時にバージョンを上げる）
const CACHE_VERSION = '2.1';
const CACHE_NAME = `supersheets-v${CACHE_VERSION}`;

// アプリのベースパス（サーバー上のディレクトリパス）
const BASE_PATH = '';

const urlsToCache = [
    `${BASE_PATH}/`,
    `${BASE_PATH}/index.html`,
    `${BASE_PATH}/styles.css`,
    `${BASE_PATH}/app.js`,
    `${BASE_PATH}/manifest.json`,
    `${BASE_PATH}/webrtc-manager.js`
];

/**
 * インストールイベント
 */
self.addEventListener('install', event => {
    event.waitUntil(
        caches.open(CACHE_NAME)
            .then(cache => {
                console.log('Opened cache:', CACHE_NAME);
                return cache.addAll(urlsToCache).catch(err => {
                    console.log('Cache addAll error:', err);
                });
            })
    );
    // 新しいService Workerをすぐに有効化
    self.skipWaiting();
});

/**
 * アクティベーションイベント
 */
self.addEventListener('activate', event => {
    event.waitUntil(
        caches.keys().then(cacheNames => {
            return Promise.all(
                cacheNames.map(cacheName => {
                    // 古いキャッシュを削除
                    if (cacheName !== CACHE_NAME && cacheName.startsWith('supersheets-')) {
                        console.log('Deleting old cache:', cacheName);
                        return caches.delete(cacheName);
                    }
                })
            );
        })
    );
    self.clients.claim();
});

/**
 * フェッチイベント（ネットワークファースト戦略 + フォールバック）
 */
self.addEventListener('fetch', event => {
    const { request } = event;

    // GET以外は処理しない
    if (request.method !== 'GET') {
        return;
    }

    // HTTPスキーム以外（chrome-extension等）は処理しない
    if (!request.url.startsWith('http://') && !request.url.startsWith('https://')) {
        return;
    }

    // HTMLとCSSはネットワークファースト（常に最新を取得）
    if (request.url.includes('.html') || request.url.includes('.css')) {
        event.respondWith(
            fetch(request)
                .then(response => {
                    // 成功時はキャッシュを更新
                    if (response && response.status === 200) {
                        const responseToCache = response.clone();
                        caches.open(CACHE_NAME)
                            .then(cache => cache.put(request, responseToCache));
                    }
                    return response;
                })
                .catch(() => {
                    // ネットワーク失敗時はキャッシュを使用
                    return caches.match(request)
                        .then(response => response || new Response('Offline', { status: 503 }));
                })
        );
        return;
    }

    // CDNリソースはネットワークファースト
    if (request.url.includes('cdnjs.cloudflare.com') || 
        request.url.includes('cdn.jsdelivr.net')) {
        event.respondWith(
            fetch(request)
                .then(response => response)
                .catch(() => caches.match(request))
        );
        return;
    }

    // その他のローカルリソースはキャッシュファースト
    event.respondWith(
        caches.match(request)
            .then(response => {
                if (response) {
                    return response;
                }
                return fetch(request).then(response => {
                    // 動的にキャッシュに追加
                    if (!response || response.status !== 200 || response.type === 'error') {
                        return response;
                    }
                    const responseToCache = response.clone();
                    caches.open(CACHE_NAME)
                        .then(cache => {
                            cache.put(request, responseToCache);
                        });
                    return response;
                });
            })
            .catch(() => {
                // フォールバック
                return new Response('Service Worker: Network error', {
                    status: 503,
                    statusText: 'Service Unavailable'
                });
            })
    );
});



/**
 * プッシュ通知
 */
self.addEventListener('push', event => {
    const data = event.data ? event.data.json() : {};
    const title = data.title || 'SuperSheets';
    const options = {
        body: data.body || '新しい更新があります',
        icon: '/icons/favicon.png',
        badge: '/icons/badge.png',
        tag: 'supersheets-notification',
        requireInteraction: false
    };

    event.waitUntil(
        self.registration.showNotification(title, options)
    );
});

/**
 * 通知クリック
 */
self.addEventListener('notificationclick', event => {
    event.notification.close();
    event.waitUntil(
        clients.matchAll({ type: 'window' }).then(clientList => {
            for (let client of clientList) {
                if (client.url === '/' && 'focus' in client) {
                    return client.focus();
                }
            }
            if (clients.openWindow) {
                return clients.openWindow('/');
            }
        })
    );
});

/**
 * メッセージハンドリング
 */
self.addEventListener('message', event => {
    const { type, payload } = event.data;

    switch(type) {
        case 'SKIP_WAITING':
            self.skipWaiting();
            break;
        case 'CLEAR_CACHE':
            caches.delete(CACHE_NAME).then(() => {
                console.log('Cache cleared');
            });
            break;
        default:
            console.log('Unknown message type:', type);
    }
});

console.log('Service Worker loaded');
