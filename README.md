# gedit-externaltools-c
External Tools written in C for gedit (v51 later)

# 概要
- これは Python 依存を除くという最新バージョンの方針により外された **External Tools** を AI を用いて **C 言語**により試作したものです。
- 機能的に再現を努めていますが、以前のものとは一部異なる或いは欠ける所があります。

【注意】
- このプラグインは gedit v51.1 で動作確認していますが利用には十分留意して下さい。
- 以前のバージョンでの確認は行っていません。

# 作業環境
Debian 7.3.8-1 (2026-12-06) x86_64 GNU/Linux(sid)
gedit v51.1

# 使用手順
1. プラグインファイルc-terminal.pluginとlibc-terminal.soを配置します：
~~~
/.local/share/gedit/plugins/
                        ├── c-terminal.plugin
                        └── libc-terminal.so
~~~
2. Menu（☰） ⇨ 設定（Preferences） ⇨ Plugins  
    [レ] C Embedded Terminal
3. Menu（☰） ⇨ View  
   Bottom Panel [レ]
4. Terminal 内の右クリックで、開かれているファイルのディレクトリへ移動出来ます。


