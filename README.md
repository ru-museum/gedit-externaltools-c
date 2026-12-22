# gedit-externaltools-c
ExternalTools-Plugin written in C for gedit (v51 later)

# 概要
- これは **Python** 依存を除くという最新バージョンの方針により外された **External Tools** を **AI** を用いて **C 言語**により試作したものです。
- 主に機能的に旧版の再現を努めていますが、以前のものとは操作に一部異なる所があります。

### 【注意】
- このプラグインは **gedit v51.1** で動作確認していますが利用には十分留意して下さい。
- 以前のバージョンでの確認は行っていません。

- その他、以下を公開しています：  
[**gedit-emb-terminal**](https://github.com/ru-museum/gedit-emb-terminal)  
Embedded-Terminal-Plugin written in C for gedit ( v51 later )  
//github.com/ru-museum/gedit-emb-terminal

# 作業環境
Debian 7.3.9-1 (2026-12-14) x86_64 GNU/Linux(sid)  
gedit v51.1

# 使用手順
1. プラグインファイル`exttools.plugin`と`libexttools.so`を配置します：
~~~
/.local/share/gedit/plugins/
                        ├── exttools.plugin
                        └── libexttools.so
~~~
2. Menu（☰） ⇨ 設定（Preferences） ⇨ Plugins  
[レ] **External Tools(C)**
3. Menu（☰） ⇨ Tools ⇨ 外部ツールの管理  
- 「外部ツールの管理」でツールを追加設定し、ショートカット・キーを紐付けます。  

# Mason.build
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

