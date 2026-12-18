# gedit-externaltools-c
External Tools written in C for gedit (v51 later)

# 概要
- これは **Python** 依存を除くという最新バージョンの方針により外された **External Tools** を **AI** を用いて **C 言語**により試作したものです。
- 機能的に再現を努めていますが、以前のものとは一部異なる或いは欠ける所があります。

【注意】
- このプラグインは **gedit v51.1** で動作確認していますが利用には十分留意して下さい。
- 以前のバージョンでの確認は行っていません。

# 作業環境
Debian 7.3.8-1 (2026-12-06) x86_64 GNU/Linux(sid)  
gedit v51.1

# 使用手順
1. プラグインファイル`externaltools-c.plugin`と`libexternaltools-c.so`を配置します：
~~~
/.local/share/gedit/plugins/
                        ├── externaltools-c.plugin
                        └── libexternaltools-c.so
~~~
2. Menu（☰） ⇨ 設定（Preferences） ⇨ Plugins  
[レ] **External Tools(C)**
3. Menu（☰） ⇨ Tools ⇨ 外部ツールの管理  
- 「外部ツールの管理」でツールを追加設定し、ショートカット・キーを紐付けます。  

