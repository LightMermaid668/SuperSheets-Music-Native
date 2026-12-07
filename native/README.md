# SuperSheets Music Native（開発中）

Qt 6 Widgets / Qt PDF を使うC++デスクトップ版です。PDF・画像を開き、ページごとにペンで書き込みます。注釈は原本を変更せず、ファイル内容のSHA-256をキーにOSのアプリデータディレクトリへ自動保存します。原本の内容を変更すると別の楽譜として扱われます。注釈はPDFへ埋め込まれず、端末間で同期されません。

「更新を確認」はGitHubのリリース（ベータ版を含む）を確認し、新しいバージョンがあればダウンロードページを開きます。更新プログラムは自動実行されません。Windowsは同じユーザーで新しいインストーラーを実行、MacはDMGのアプリをApplicationsへコピーして更新します。GitHubへの通信が必要です。

Qt 6.5以上（Widgets、PDF）、CMake 3.21以上、C++17コンパイラが必要です。Windowsはx64向けQtとMSVC、Macはarm64向けQtとXcode Command Line Toolsを使用します。

```sh
cmake -S native -B build -DCMAKE_PREFIX_PATH=/path/to/Qt
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

WindowsやmacOSでの配布には、それぞれQtの`windeployqt`、`macdeployqt`による依存ライブラリの同梱が必要です。CIは両OSでテストを実行し、WindowsのインストーラーとMacのDMGを作成して、インストール後またはDMG内からの起動を検査します。成果物は署名・公証されていないため、OSの警告が表示される場合があります。Qtおよび同梱する外部ライブラリのライセンス条件を確認・対応してから一般配布してください。

PDF表示・ページ移動・ペン・色選択・元に戻すを実装しています。Linuxでビルドと画像への注釈の保存・再読込、およびPDFページ移動の自動テストを確認済みです。Windows x64とApple Silicon Mac向けのCI定義は用意しましたが、その実行結果と実機でのペン入力は未確認です。既存Web版のWebRTC同期、QR接続、PWA、注釈のPDF書き出しは未移植です。
