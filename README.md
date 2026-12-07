# SuperSheets Music 🎵

> C++・Qtによるデスクトップ版は [native/README.md](native/README.md) を参照してください。ネイティブ版は開発中で、この下で説明するWeb版の同期機能などはまだ移植されていません。

複数デバイスで楽譜を同期して表示するPWA（Progressive Web App）アプリケーション

[![PWA](https://img.shields.io/badge/PWA-enabled-blue.svg)](https://web.dev/progressive-web-apps/)
[![Offline](https://img.shields.io/badge/Offline-Ready-green.svg)](https://web.dev/offline/)
[![WebRTC](https://img.shields.io/badge/WebRTC-enabled-orange.svg)](https://webrtc.org/)

## 概要

SuperSheets Musicは、楽譜（PDFファイルや画像ファイル）を全画面で表示し、WebRTCを使用して複数のデバイス間でページを同期できるモダンなPWAアプリです。演奏中の譜めくりを複数の楽器奏者間で同期したり、タブレット複数台で見開き表示を実現できます。

## 主な機能

### 📱 PWA機能
- **インストール可能**: デバイスのホーム画面にインストール
- **オフライン対応**: Service Workerによるオフライン機能
- **高速ロード**: キャッシュによる高速な起動
- **レスポンシブ**: あらゆるデバイスサイズに対応

### 📄 楽譜表示機能
- **高画質レンダリング**: PDF.jsによる高品質なPDF表示
- **複数ページ対応**: 複数ページのPDFをサポート
- **画像形式対応**: JPG、PNG、GIF形式の楽譜画像
- **ページナビゲーション**: ボタン、矢印キー、スワイプでページ移動

### 🔗 マルチデバイス同期
- **WebRTC接続**: PeerJSを使用したP2P接続
- **QRコード接続**: QRコードスキャンで簡単に接続
- **リアルタイム同期**: ページめくりを複数デバイスで同期
- **ページオフセット設定**: 同じページまたは次のページを表示（見開き対応）
- **ホスト/ゲストモード**: 1台のホストデバイスから複数のゲストデバイスを制御

### 📐 操作機能
- **タッチ操作**: 左右端タップでページ移動、スワイプでページめくり
- **キーボード操作**: 矢印キー、スペース、PageUp/PageDown対応
- **自動メニュー**: 画面上部タップでメニュー表示（5秒で自動非表示）

## 使い方

### 基本操作

1. **楽譜を選択**
   - 「📁 楽譜を選択」ボタンをクリック
   - PDF、JPG、PNG、またはGIF形式のファイルを選択

2. **ページナビゲーション**
   - **タッチ操作**: 
     - 画面左端をタップ → 前のページへ
     - 画面右端をタップ → 次のページへ
     - 左右にスワイプ → ページめくり
   - **ボタン**: ◀前/次▶ボタンでページ移動
   - **キーボード**: 
     - 矢印キー（←/→）、PageUp/PageDown → ページ移動
     - スペースキー → 次のページへ
     - Home/End → 最初/最後のページへ

3. **メニュー表示**
   - 画面上部をクリックまたはタップでメニューを表示
   - 5秒間操作がないと自動で非表示

4. **スライダー操作**
   - ボトムメニューのスライダーで任意のページへジャンプ

4. **スライダー操作**
   - ボトムメニューのスライダーで任意のページへジャンプ

### マルチデバイス同期

複数のデバイスで楽譜を同期して表示できます。譜めくりを同期したり、2台のタブレットで見開き表示を実現できます。

#### ホストデバイス（接続元）の設定

1. 楽譜を開いた状態で「🔗 デバイス接続」ボタンをクリック
2. QRコードと接続コードが表示されます
3. QRコードをスクリーンショットまたは「リンクを共有」で共有

#### ゲストデバイス（接続先）の設定

**方法1: QRコードスキャン（推奨）**
1. ホーム画面で「📷 QRコード読み込み」ボタンをタップ
2. カメラへのアクセスを許可
3. ホストデバイスのQRコードをスキャン
4. 自動的にホストデバイスに接続され、楽譜が転送されます

**方法2: リンクから接続**
1. ホストデバイスから共有されたリンクを開く
2. 自動的にホストデバイスに接続され、楽譜が転送されます

**接続後の設定**
- 「📖 ページ設定」ボタンから表示モードを選択：
  - **同じページを表示**: ホストと同じページを表示（デフォルト）
  - **次のページを表示**: ホストの次のページを表示（見開き表示用）

#### 同期の仕組み

- **ホストデバイスで譜めくり**: 全デバイスが1ページずつ同期
- **ゲストデバイスで譜めくり**: 全デバイスが2ページずつ同期（見開き対応）
- 接続中はページ位置がリアルタイムで同期されます

### PWAとしてインストール

#### デスクトップ（Chrome/Edge）
1. アドレスバー右側の「インストール」アイコンをクリック
2. または、ページ内の「インストール」ボタンをクリック
3. 確認ダイアログで「インストール」を選択

#### モバイル（Android）
1. Chromeで開き、メニュー（⋮）から「ホーム画面に追加」を選択
2. または、ページ内の「インストール」ボタンをタップ
3. ホーム画面にアイコンが追加されます

#### iOS（Safari）
1. Safariで開き、共有ボタン（□↑）をタップ
2. 「ホーム画面に追加」を選択
3. ホーム画面にアイコンが追加されます

## 対応ファイル形式

### PDF
- 標準的なPDFファイル (.pdf)
- 複数ページのPDFドキュメント

### 画像
- JPEG (.jpg, .jpeg)
- PNG (.png)
- GIF (.gif)

## 技術スタック

- **フロントエンド**: Vanilla JavaScript (ES6+)
- **スタイリング**: CSS3（カスタムプロパティ、Grid、Flexbox）
- **PWA**: Service Worker、Web App Manifest
- **PDF表示**: PDF.js（CDN経由）
- **WebRTC**: PeerJS（P2P通信）
- **QRコード**: QRCode.js（QRコード生成）
- **依存関係**: すべてCDN経由で提供（ビルドプロセス不要）

## プロジェクト構成

```
SuperSheets-Music/
├── README.md                    # このファイル
└── supersheetsmusic/
    ├── index.html              # メインHTMLファイル
    ├── manifest.json           # PWAマニフェスト
    ├── sw.js                   # Service Worker
    ├── app.js                  # アプリケーションロジック
    ├── webrtc-manager.js       # WebRTC接続管理
    ├── styles.css              # スタイルシート
    └── icons/                  # PWAアイコン
        ├── favicon.ico
        ├── favicon-16x16.png
        ├── favicon-32x32.png
        ├── apple-touch-icon.png
        ├── android-chrome-192x192.png
        ├── android-chrome-512x512.png
        └── site.webmanifest
```

## ブラウザ対応

| ブラウザ | バージョン | PWA対応 | WebRTC対応 |
|---------|-----------|---------|------------|
| Chrome  | 90+       | ✅      | ✅         |
| Edge    | 90+       | ✅      | ✅         |
| Safari  | 14+       | ⚠️*     | ✅         |
| Firefox | 88+       | ✅      | ✅         |
| Opera   | 76+       | ✅      | ✅         |

*Safari: ホーム画面への追加として実装

## 開発

### ローカル開発環境

1. **リポジトリのクローン**
```bash
git clone https://github.com/LightMermaid668/SuperSheets-Music.git
cd SuperSheets-Music
```

2. **HTTPサーバーで起動**

Service WorkerはHTTPSまたはlocalhostでのみ動作します。

```bash
# Python 3
python3 -m http.server 8000

# Node.js
npx serve

# PHP
php -S localhost:8000
```

3. **ブラウザで開く**
```
http://localhost:8000/
```

### Service Workerのテスト

#### キャッシュのクリア
Developer Consoleで実行:
```javascript
caches.keys().then(keys => keys.forEach(key => caches.delete(key)))
```

#### Service Workerの更新
Developer Consoleで実行:
```javascript
navigator.serviceWorker.getRegistrations().then(regs => 
  regs.forEach(reg => reg.unregister())
)
```

### カスタマイズ

#### テーマカラーの変更
[styles.css](supersheetsmusic/styles.css)のCSS変数を編集:
```css
:root {
  --primary-color: #CC561E;  /* メインカラー */
  --bg-color: #000000;       /* 背景色 */
}
```

#### キャッシュバージョンの更新
[sw.js](supersheetsmusic/sw.js)でキャッシュバージョンを変更:
```javascript
const CACHE_VERSION = '1';
```

## キーボードショートカット

| キー | 機能 |
|------|------|
| `←` / `PageUp` | 前のページ |
| `→` / `PageDown` | 次のページ |
| `Space` | 次のページ |
| `Home` | 最初のページ |
| `End` | 最後のページ |

## 今後の拡張予定

- [ ] ドラッグ&ドロップによるファイル読み込み
- [ ] 複数ファイルの切り替え機能（プレイリスト）
- [ ] しおり機能（最後に開いたページを記憶）
- [ ] 画像の回転機能
- [ ] クラウドストレージ連携（Google Drive、Dropbox）
- [ ] ダークモード選択機能
- [ ] メトロノーム機能
- [ ] 自動譜めくり機能（タイマー設定）

## ライセンス

MIT License

## 製作者

**岩崎壮佑 (Sosuke Iwasaki)**

## バージョン情報

- **現在のバージョン**: 1.2
- **リリース日**: 2026年2月8日

### 変更履歴

- **v1.2** (2026/2/8)
  - WebRTCマルチデバイス同期機能の追加
  - ページオフセット設定機能（見開き表示対応）
  - QRコード接続機能
  - ホスト/ゲストモード
  
- **v1.0**
  - 初回リリース
  - PDF・画像表示機能
  - PWA対応

## 貢献

プルリクエストや機能提案を歓迎します！

## サポート

問題が発生した場合は、GitHubのIssuesセクションで報告してください。

---

**SuperSheets Music** - 複数デバイスで楽譜を同期 🎵📖
