# NOVA OS 進捗

最終更新: 2026-11-17 夜（QEMU検証完了時点）

## 完成（QEMUで実際に起動・操作確認済み）
- [x] multiboot2ヘッダ、32bitエントリからlong mode遷移（ページテーブル4GiBアイデンティティマップ、GDT、SSE有効化）
- [x] フレームバッファ描画（multiboot2タグ使用、1024x768x32、ダブルバッファ、BIOS/VBE=0xFD000000 と UEFI/GOP=0x80000000 の両方で確認）
- [x] IDT、PIC再マップ、PITタイマー100Hz、PS/2キーボード割り込み、PS/2マウス割り込み
- [x] 物理メモリ管理（メモリマップ→ビットマップアロケータ、511MB認識）、簡易ヒープ（first-fit free list）
- [x] プリエンプティブ・スケジューラ（50msラウンドロビン、カーネルスレッド3本、ワーカーカウンタが画面上で増加するのを確認）
- [x] RAMファイルシステム（作成/一覧/読み書き、ターミナルの ls/cat/touch で操作確認）＋システムコール風内部API
- [x] GUIデスクトップ: グラデーション壁紙、タスクバー（スタートボタン、RTC時計）、スタートメニュー、デスクトップアイコン、ウィンドウ3種（ターミナル/システム情報/設定）、ドラッグ移動、閉じるボタン、フォーカス切替
- [x] ターミナルコマンド: help, about, clear, mode modern/classic, time, mem, uptime, threads, ls, cat, touch, echo（sendkeyで実行確認）
- [x] デザインモード2種: NOVA Modern / Classic Mode を設定画面のボタンとスタートメニューで切替（マウスクリックで切替確認、screenshot-classic.png）
- [x] 8x16ビットマップフォント埋め込み（src/font.h、ASCII 32-126、tools/gen_font.py で生成）
- [x] build.sh でISO生成（nova-os.iso、約12MB、BIOSブート確認）
- [x] install.sh でUEFIディスクイメージ（nova-disk.img、64MB）生成、OVMFでディスクから起動確認（screenshot-disk-boot.png）

## 未完・未検証（正直な記録）
- [ ] ユーザーモード（ring 3）分離 — 未実装。システムコールは内部APIのみ
- [ ] 永続FS/ストレージドライバ — 未実装（RAM FSのみ）。OS内蔵インストーラーはなく、インストールはホスト側 install.sh
- [ ] ウィンドウリサイズ、マウスホイール、解像度変更UI（解像度はブートローダー側設定のみ）、壁紙の画像ファイル変更（グラデーション生成のみ）
- [ ] 実機 / VirtualBox での起動 — 未検証
- [ ] 長時間稼働の安定性テスト — 未実施

## 検証の詳細
TESTS.md を参照。スクリーンショット: screenshot-desktop.png / screenshot-classic.png / screenshot-disk-boot.png
