# gedit-externaltools-c
ExternalTools-Plugin written in C for gedit (v51 later)

# 概要
- これは **Python** 依存を除くという最新バージョンの方針により外された **External Tools** を **Google検索（AI）** を用いて **C 言語**により試作したものです。
- 主に機能的に旧版の再現を努めていますが、以前のものとは操作に若干異なる場合があります。
- `terminal` プラグイン用には以下を公開しています：  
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
1. プラグインファイル`exttools.plugin`と`libexttools.so`を配置します：
~~~
/.local/share/gedit/plugins/
                        ├── exttools.plugin
                        └── libexttools.so
~~~
2. Menu（☰） ⇨ 設定（Preferences） ⇨ Plugins  
[レ] **C External Tools**
3. Menu（☰） ⇨ Tools ⇨ 外部ツールの管理  
- 「外部ツールの管理」でツールを追加設定し、ショートカット・キーを紐付けます。  

# 自身によるコンパイル
- ソースから自身でコンパイル出来ます。

## 必要なビルド用パッケージ（依存関係）
- ビルドには以下の開発用ヘッダ（-dev / -devel）と `meson`（或いは `gcc`）が必要です。  
• libgedit-tepl-dev / libgedit-gtksourceview-dev / libgedit-amtk-dev  
• libpeas-dev  
• libgtk-3-dev
- コンパイラーによる容量差は以下の通りです：  
`Meson.build`: 138.1 KiB  
`gcc`: 80.2 KiB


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
$ gcc -shared -fPIC exttools.c -o libexttools.so $(pkg-config --cflags libgedit-tepl-6 --libs gedit libpeas-2 vte-2.91)
~~~
　　⇨ 作業ディレクトリ内に libexttools.so が生成されます。  
  
　システムにインストールします：
~~~
$ cp libc-terminal.so c-terminal.plugin ~/.local/share/gedit/plugins/
~~~
# TODO
Snippets







