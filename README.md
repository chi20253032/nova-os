# NOVA OS

独自カーネルを搭載した x86_64 向けの実験的デスクトップOSです。カーネル本体は C とアセンブリでゼロから実装しており、Linux / Windows / BSD 等の既存カーネルは流用していません。ブートローダーとしてのみ GRUB（multiboot2）を使用しています。

## 成果物

| ファイル | 内容 |
|---|---|
| `nova-os.iso` | GRUB付きブータブルISO（BIOS/SeaBIOSブートで検証済み） |
| `nova-disk.img` | UEFI（OVMF）で起動できるインストール済みディスクイメージ（install.shで生成、起動検証済み） |
| `screenshot-desktop.png` | QEMUで実際に起動したデスクトップ（NOVA Modern） |
| `screenshot-classic.png` | マウス操作で設定を開き Classic Mode に切り替えた画面 |
| `screenshot-disk-boot.png` | nova-disk.img からUEFI起動した画面 |
| `src/` | カーネル＋GUIの全ソースコード |
| `build.sh` | ISOビルドスクリプト |
| `install.sh` | ディスクイメージへのインストールスクリプト |
| `TESTS.md` | 検証項目と結果 |
| `PROGRESS.md` | 実装状況（完成/未完の正直な記録） |

## アーキテクチャ

- **ブート**: multiboot2 → 32bitエントリでページテーブル（4GiBアイデンティティマップ、2MiBページ）とGDTを構築し long mode (64bit) へ遷移
- **描画**: multiboot2フレームバッファタグ（1024x768x32）への直接描画＋ダブルバッファ
- **割り込み**: IDT、PIC再マップ（0x20/0x28）、PITタイマー 100Hz、PS/2キーボード（IRQ1）、PS/2マウス（IRQ12）
- **メモリ**: multiboot2メモリマップに基づくビットマップ物理メモリアロケータ、簡易ヒープ（first-fit）
- **スケジューラ**: タイマー割り込みによるプリエンプティブ・ラウンドロビン（50ms）。カーネルスレッド3本（GUI＋ワーカー2本、System Infoにカウンタ表示）
- **ファイルシステム**: RAMファイルシステム（作成/一覧/読み書き）。システムコール風の内部API（`sys_create`等）を境界として用意
- **GUI**: ウィンドウマネージャ（ドラッグ移動、閉じる、フォーカス/Zオーダー、タスクバー、スタートメニュー、デスクトップアイコン）、ターミナル、システム情報、設定アプリ、RTC時計
- **テーマ**: 「NOVA Modern」（ダーク、角丸、半透明風）と「Classic Mode」（青・ベージュ系のクラシック配色。商標・ロゴ・素材は不使用）を設定画面/スタートメニュー/ターミナルコマンドで切替

## ビルド手順

必要なもの: gcc, binutils, nasm, xorriso, grub (grub-mkrescue), mtools, python3-PIL（フォント生成・テスト用）, qemu-system-x86_64（検証用）

```sh
./build.sh        # build/kernel.bin と nova-os.iso を生成
```

フォント（`src/font.h`、8x16ビットマップ、ASCII 32-126）は `tools/gen_font.py` で生成してソースツリーに埋め込み済みです。再生成する場合のみ DejaVu Sans Mono が必要です。

## 起動方法（QEMU）

```sh
qemu-system-x86_64 -cdrom nova-os.iso -m 512
```

## インストール手順

`install.sh` はループデバイス不要で、UEFIブート可能なディスクイメージ `nova-disk.img` を生成します（GRUB x86_64-efi の BOOTX64.EFI＋カーネルを FAT パーティションに配置）。

```sh
./install.sh
# 起動確認（OVMF使用）:
cp /usr/share/OVMF/OVMF_VARS_4M.fd /tmp/vars.fd
qemu-system-x86_64 -m 512 \
  -drive if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/OVMF_CODE_4M.fd \
  -drive if=pflash,format=raw,file=/tmp/vars.fd \
  -drive format=raw,file=nova-disk.img
```

実機のUSBメモリ等への書き込みは、このイメージを dd 等で書き込む手順になりますが、実機での起動確認は行っていません（未検証）。

## 操作方法

- **マウス**: ウィンドウのタイトルバーをドラッグで移動、右上の × で閉じる。デスクトップアイコン/タスクバー/スタートメニューからアプリ起動
- **スタートメニュー**: アプリ起動とデザインモード切替
- **設定アプリ**: 「NOVA Modern」「Classic Mode」ボタンでテーマ切替
- **ターミナルコマンド**: `help`, `about`, `clear`, `mode modern`, `mode classic`, `time`, `mem`, `uptime`, `threads`, `ls`, `cat <file>`, `touch <file>`, `echo <text>`

## 未完・制限（正直な記録）

- ユーザーモード（ring 3）分離は未実装。システムコールは内部APIとしてのみ存在します
- 永続ストレージ用ファイルシステム/ドライバは未実装（RAM FSのみ）。ディスクへのOSインストールはホスト側スクリプトで行います
- マウスホイール、ウィンドウのリサイズ、複数ワークスペース等は未実装
- 実機（仮想環境以外）での起動は未検証
