# gedit-externaltools-c
ExternalTools-Plugin written in C for gedit (v51 later)

# 概要
- これは **Python** 依存を除くという最新バージョンの方針により外された **External Tools** を **Google検索（AI）** を用いて **C 言語**により試作したものです。
- 主に機能的に旧版の再現を努めていますが、以前のものとは操作に若干異なる場合があります。
- その他のプラグインを公開しています：  
[**gedit-snippets-c**](https://github.com/ru-museum/gedit-snippets-c/blob/main/README.md)  
Snippets-Plugin written in C for gedit(v51 later)  
//github.com/ru-museum/gedit-snippets-c  
[**gedit-emb-terminal**](https://github.com/ru-museum/gedit-emb-terminal)  
Embedded-Terminal-Plugin written in C for gedit ( v51 later )  
//github.com/ru-museum/gedit-emb-terminal

### 【注意】
- このプラグインは **gedit v51.1** で動作確認していますが利用には十分留意して下さい。
- 以前のバージョン及び `Flatpak` 版での確認は行っていません。

# 作業環境
Debian 7.3.9-1 (2026-12-14) x86_64 GNU/Linux(sid)  
gedit v51.1  
gcc (Debian 16.2.0-9) 16.2.0  
meson 1.12.1

# 使用手順
1. プラグインの配置：
~~~
/.local/share/gedit/plugins/
                        ├── exttools.plugin
                        └── libexttools.so
~~~
2. プラグインの有効化：  
 Menu（☰） ⇨ 設定（Preferences） ⇨ Plugins  
[レ] &nbsp;&nbsp;**C External Tools**
3. 管理画面を開く：  
`Menu`（&#9776;） ⇨ `Tools` ⇨ `External Tools` ⇨ `Manage External Tools..`  
4. `Manage External Tools`（外部ツールの管理）で `Tool` を追加設定し、`Shortcut`キーを紐付けます。  
参照：**External Tools の使用方法**

# 自身によるコンパイル
- `exttools.c` を修正したい、或いは自身でコンパイルする場合は以下の手順で出来ます：
## 必要なビルド用パッケージ（依存関係）
- ビルドには以下の開発用ヘッダ（-dev / -devel）と `meson`（或いは `gcc`）が必要です。  
• libgedit-tepl-dev / libgedit-gtksourceview-dev / libgedit-amtk-dev  
• libpeas-dev  
• libgtk-3-dev
- コンパイラによる容量差は以下の通りです：

| コンパイラ | 容量(KiB) |   
| --- | --- |
| `Meson.build` | 138.1 |   
| `gcc` | 80.2 | 

## （A）Meson.build
- `project` 名`gedit-c-exttools`は自由に変更可能です： 
~~~
project('gedit-c-exttools', 'c')
~~~
- 場合により`libpeas-1.0`が必要な時は以下にします：
~~~
peas_dep = dependency('libpeas-1.0')
~~~
- 通常 **`build`** 時は`prefix`を `.local` に指定します：
~~~
$ meson setup build --prefix=$HOME/.local
$ ninja -C build install
~~~
`/.local/share/gedit/plugins` 以下にインストールされます。

## （B）gcc
- `gcc` でもコンパイル可能です：
~~~
$ gcc -shared -fPIC exttools.c $(pkg-config --cflags --libs gedit libpeas-2) -o libexttools.so
~~~
　　⇨ 作業ディレクトリ内に libexttools.so が生成されます。  
  
　システムにインストールします：
~~~
$ cp libexttools.so exttools.plugin ~/.local/share/gedit/plugins/
~~~

# External Tools の使用方法

## 管理画面の設定と動作

<table>
  <thead>
    <tr>
      <th>設定項目</th>
      <th>内容</th>
      <th>入力オプション</th>
      <th>動作</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td rowspan="3"><b>Save</b></td>
      <td rowspan="3">保存</td>
      <td>Nothing</td>
      <td>何もしない </td>
    </tr>
    <tr>
      <td>Current document</td>
      <td>現在のドキュメントのみ保存してから実行（gcc 等に便利）</td>
    </tr>
    <tr>
      <td>All documents</td>
      <td>開いている全ドキュメントを保存してから実行</td>
    </tr>
    <tr>
      <td rowspan="5"><b>Input</b></td>
      <td rowspan="5">標準入力への渡し方</td>
      <td>Nothing</td>
      <td>何も渡さない</td>
    </tr>
    <tr>
      <td>Current document</td>
      <td>ドキュメント全体のテキストを標準入力へ流す</td>
    </tr>
    <tr>
      <td>Current selection</td>
      <td>選択範囲（未選択時はドキュメント全体）を流す</td>
    </tr>
    <tr>
      <td>Current line</td>
      <td>カーソル行のテキストを流す</td>
    </tr>
    <tr>
      <td>Current word</td>
      <td>カーソル位置の単語を流す</td>
    </tr>
    <tr>
      <td rowspan="5"><b>Output</b></td>
      <td rowspan="5">実行結果の出力先</td>
      <td>Display in bottom pane</td>
      <td>下部パネルにリアルタイム出力（デフォルト）</td>
    </tr>
    <tr>
      <td>Replace current document</td>
      <td>実行完了後、ドキュメント全体を出力で置換</td>
    </tr>
    <tr>
      <td>Replace current selection</td>
      <td>実行完了後、選択範囲を出力で置換</td>
    </tr>
    <tr>
      <td>Insert at cursor position</td>
      <td>実行完了後、カーソル位置に出力を挿入</td>
    </tr>
    <tr>
      <td>Create new document</td>
      <td>新規タブを作成して出力を書き込む</td>
    </tr>
    <tr>
      <td rowspan="4"><b>Applicability</b></td>
      <td rowspan="4">実行条件</td>
      <td>All documents</td>
      <td>常に実行可能</td>
    </tr>
    <tr>
      <td>All documents except untitled</td>
      <td>未保存（無題）のドキュメントでは実行をスキップ</td>
    </tr>
    <tr>
      <td>Local files only</td>
      <td>ローカルファイル（file://）のみ実行可能</td>
    </tr>
    <tr>
      <td>Remote files only</td>
      <td>リモートファイルのみ実行可能</td>
    </tr>
    <tr>
      <td><b>Languages</b></td>
      <td>対象言語ID</td>
      <td>All documents</td>
      <td>カンマ区切りで <i>c, cpp, python3</i> のように指定（空欄なら全言語対象)。現在のドキュメントの GtkSourceLanguage ID と一致しない場合は実行をスキップします。</td>
    </tr>
  </tbody>
</table>

## 環境変数
- `ExternalTools` の使用法も含め以下を参照して下さい：   
[**Apps/Gedit/Plugins/ExternalTools**](https://wiki.gnome.org/Apps/Gedit/Plugins/ExternalTools)  
//wiki.gnome.org/Apps/Gedit/Plugins/ExternalTools
- 使用出来る**環境変数**は以下のものがあります。

| 環境変数名 | 値の取得内容 | 備考 |
| --- | --- | --- | 
| $GEDIT_CURRENT_DOCUMENT_PATH | 現在のファイルのフルパス | 未保存の場合は空 |
| $GEDIT_CURRENT_DOCUMENT_DIR | 現在のファイルがあるディレクトリパス | 未保存の場合は空 |
| $GEDIT_CURRENT_DOCUMENT_NAME | 現在のファイル名（拡張子付き） | | 
| $GEDIT_CURRENT_DOCUMENT_URI | 現在のファイルのURI（file:///...） |  | 
| $GEDIT_CURRENT_DOCUMENT_SCHEME | URIのスキーム（ローカルなら file）	| | 
| $GEDIT_CURRENT_DOCUMENT_TYPE | ドキュメントのMIMEタイプ | 例: text/x-python|
| $GEDIT_CURRENT_DOCUMENT_LANGUAGE | 構文強調の言語ID | 外部ツールで利用可|
| $GEDIT_DOCUMENTS_PATH | 開いている全ファイルのパス（スペース区切り）	| | 
| $GEDIT_DOCUMENTS_URI | 開いている全ファイルのURI（スペース区切り） | | 
| $GEDIT_CURRENT_LINE | カーソルがある行のテキスト全体 | | 
| $GEDIT_CURRENT_LINE_NUMBER | カーソルがある行番号	| | 
| $GEDIT_CURRENT_WORD | カーソル位置にある単語	| | 
| $GEDIT_SELECTED_TEXT | 現在選択されている文字列 | | 
| $GEDIT_CWD | gedit の現在の作業ディレクトリ | 外部ツールで利用可|
| $GEDIT_FILE_BROWSER_ROOT | ファイルブラウザパネルのルートディレクトリ | 外部ツール（gedit 3.9以降）|

## (A) 動作の確認
1. 添付の `Hello` ファイルを `/.config/gedit/tools/` に保存します。
2. 任意のタブで `<Control>` + `<Shift>` + `H` を押しますと結果が `Tool Output` に表示されます。

## (B) 添付script(Tex 用) の利用 
- 利用には `Latex` 環境（`texlive`、エンジンの `lualatex`) が必要です。
~~~
# apt-get install texlive-luatex
~~~
1. Menu（&#9776;） ⇨ `Tools` ⇨ `External Tools` ⇨ `Manage External Tools..` で管理画面を開きます。  
2. 画面左下 `+ New` ボタンで `Tool` を新規作成します。
3. 各設定値を入力します：
 
| 項目 | 設定値 |
| --- | --- |
| **Tool Name** | Lualatex Build |
| **Shortcut** | &lt;Alt&gt;F5 |
| **Edit** | script(`lualatex-build.sh`) を貼付けます |
| **Save** | Current document |
| **Input** | Current document |
| **Output** | Display in bottom pane |
| **Applicability** | Local files only |
| **Languages** | latex |

4. `Save Tool` で保存し管理画面を閉じます。  
※ 追加された `tools` は`/.config/gedit/tools/` に保存されます。
5. 任意の `.tex` ファイルを開き、`<Alt>F5` を押すと `Bottom Pane` の `Tool Output` に 処理内容が表示され `PDF` が開かれます。  
※ `PDF` を開くには、`PDFViewer`（Atril）が必要です。  
`PDFViewer` は以下で望みのものに変更可能です：
~~~
49行目：  atril $FILE_PDF   # atril 部分を変更
~~~

# 利用上の注意 
- 利用に当たっては著作権に配慮し、以下の「**AI による概要**」を参考にして下さい。

## Googleの規約上の扱い
- 所有権の主張なし：Googleの生成AI関連規約では、ユーザーが作成したオリジナルコンテンツについて、Googleが所有権を主張しない旨が定められています。
- 他者への類似出力：Googleは同一または類似のコンテンツを他者に対して生成する権利などを留保しています。
- 禁止事項の遵守：他者の知的財産権（著作権・商標権）やプライバシー・肖像権を侵害するコンテンツの作成・配布は禁止されています。詳細はGoogleの生成 AI の使用禁止に関するポリシーで確認できます。

## google検索のaiでアプリ開発 著作権侵害

#### AI による概要

Googleの検索やAI機能を使ってアプリ開発をする場合、既存のプログラムや素材と酷似し、かつ「依拠性（既存のものを参考にして作ったこと）」と「類似性」が認められると著作権侵害になる可能性があります。
検索のAI回答やチャットAIで得たコードをそのままアプリに組み込む際は、次の点に気をつけてください。

#### 著作権侵害が問題になりやすいポイント

- 既存コード・素材との一致：AIが出力したコードやUI・画像素材が、他人の著作物と高い類似性を持つとリスクが高まります。
- 依拠性：AIが学習データや検索結果をもとに生成した出力に、元の表現が色濃く残っていると「依拠性」が争点になり得ます。
- 公開・商用利用時のリスク：自分だけで動かす段階より、ストア配信や販売・配布をする段階の方が権利者から指摘・請求されるリスクが大きくなります。
- AI生成物自身の著作権：人間が道具として使い、創作的な工夫や修正を加えた場合は著作物になり得ますが、AIが自律的に作っただけの部分には原則として著作権が発生しません。

#### 実用上の対策

- 人間による確認と書き換え：AIの出力をそのまま使わず、構造や実装を自分で確認・修正し、独自の工夫を加えます。
- 類似コードや素材のチェック：不自然なほど特徴的な処理や素材がないか確認し、必要に応じて検索などで類似物を調べます。
- ライセンス・利用規約の確認：外部ライブラリや画像・音声などの素材を混ぜる場合は、それぞれのライセンス条件（商用可か、クレジット表記が必要かなど）を確認します。





