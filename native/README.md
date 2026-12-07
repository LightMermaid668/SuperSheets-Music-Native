# SuperSheets Music Native（開発中）

Qt 6 Widgets / Qt PDF を使うC++デスクトップ版です。PDF・画像を開き、ページごとにペンで書き込みます。注釈は原本を変更せず、ファイル内容のSHA-256をキーにOSのアプリデータディレクトリへ自動保存します。原本の内容を変更すると別の楽譜として扱われます。注釈はPDFへ埋め込まれず、端末間で同期されません。

画面はQt Widgetsの各OS向けスタイルを使用し、ファイル選択やメニューバーはOSの機能を利用します。Macでは標準のフルスクリーン操作にも対応します。Qtが描画する部品もあるため、すべてがAppKitやWinUIの部品ではありません。

ツールバーまたは「表示」メニューから、1ページ・見開き・縦スクロールを切り替えられます。見開きでは前後ボタンで2ページずつ移動し、任意のページ番号も指定できます。「表示」メニューから拡大・縮小・画面に合わせる・フルスクリーンを選べます。楽譜にフォーカスがある時は、前ページは左・上・PageUp、次ページは右・下・PageDown・スペース、最初／最後はHome／End、拡大は `+`／`=`、縮小は `-` で操作できます。ページ番号などの入力中は通常の入力操作を優先します。ペンの書き込みは表示モードを切り替えてもページごとに保存されます。

「更新を確認」はGitHubのリリース（ベータ版を含む）を確認し、新しいバージョンがあればダウンロードページを開きます。更新プログラムは自動実行されません。Windowsは同じユーザーで新しいインストーラーを実行、MacはDMGのアプリをApplicationsへコピーして更新します。GitHubへの通信が必要です。

Qt 6.5以上（Widgets、PDF）、CMake 3.21以上、C++17コンパイラが必要です。Windowsはx64向けQtとMSVC、Macはarm64向けQtとXcode Command Line Toolsを使用します。

```sh
cmake -S native -B build -DCMAKE_PREFIX_PATH=/path/to/Qt
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

WindowsやmacOSでの配布には、それぞれQtの`windeployqt`、`macdeployqt`による依存ライブラリの同梱が必要です。CIは両OSでテストを実行し、WindowsのインストーラーとMacのDMGを作成して、インストール後またはDMG内からの起動を検査します。成果物は署名・公証されていないため、OSの警告が表示される場合があります。Qtおよび同梱する外部ライブラリのライセンス条件を確認・対応してから一般配布してください。

macOSでアプリアイコンを含めて手動ビルドする場合は、構成前に [native.yml](../.github/workflows/native.yml) の「Prepare macOS icon」手順を実行して `build/AppIcon.icns` を作成してください。Windowsでは付属の `AppIcon.ico` が実行ファイルとインストーラーに組み込まれます。

PDF表示・ページ移動・ペン・色選択・元に戻すを実装しています。Linuxでビルドと画像への注釈の保存・再読込、およびPDFページ移動の自動テストを確認済みです。Windows x64とApple Silicon Mac向けのCI定義は用意しましたが、その実行結果と実機でのペン入力は未確認です。既存Web版のWebRTC同期、QR接続、PWA、注釈のPDF書き出しは未移植です。
